#include "CIHidingFurniture.h"
#include "Catch_ItCharacter.h"
#include "UI/CIGameAudio.h"
#include "State/CIPlayerState.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameMode/CIGameModeBase.h"

// 캐릭터의 PlayerState에서 역할을 읽음
static bool HasRole(const AActor* Actor, ECIPlayerRole Role)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	const ACIPlayerState* PS = Pawn ? Pawn->GetPlayerState<ACIPlayerState>() : nullptr;
	return PS && PS->PlayerRole == Role;
}

bool ACIHidingFurniture::CanInteract(AActor* Interactor) const
{
	const bool bCanHide = bIgnoreRoleForTest || HasRole(Interactor, ECIPlayerRole::Thief);
	const bool bCanSearch = bIgnoreRoleForTest || HasRole(Interactor, ECIPlayerRole::Police);

	// 비어 있음 | 도둑 은신 가능 경찰 수색 가능
	if (!HiddenActor)
	{
		return bCanHide || bCanSearch;
	}

	// 숨어있기 | 나오기
	if (HiddenActor == Interactor)
	{
		return true;
	}

	// 다른 플레이어가 숨어 있음 | 경찰만 수색 가능
	return bCanSearch;
}

void ACIHidingFurniture::Interact(AActor* Interactor)
{
	// 서버에서만 실행
	if (!HasAuthority() || !IsValid(Interactor))
	{
		return;
	}

	const bool bCanHide = bIgnoreRoleForTest || HasRole(Interactor, ECIPlayerRole::Thief);
	const bool bCanSearch = bIgnoreRoleForTest || HasRole(Interactor, ECIPlayerRole::Police);

	// 비어 있음
	if (!HiddenActor)
	{
		// 도둑 은신
		if (bCanHide)
		{
			HiddenActor = Interactor;
			OnRep_HiddenActor(); // 서버에서는 RepNotify가 자동 호출되지 않으므로 직접 호출
			// 숨김이 적용된 뒤 한 번만 재생함. 나오기나 경찰 확인에는 소리 안 냄
			MulticastPlayHideSound();

			UE_LOG(LogTemp, Log, TEXT("[Hiding][Server] %s entered %s"), *GetNameSafe(Interactor), *GetName());
			return;
		}

		// 경찰 빈 가구 수색. 아무 일도 안 일어남
		UE_LOG(LogTemp, Log, TEXT("[Hiding][Server] %s searched %s -> empty"), *GetNameSafe(Interactor), *GetName());
		return;
	}

	// 숨어있다가 나오기
	if (HiddenActor == Interactor)
	{
		HiddenActor = nullptr;
		OnRep_HiddenActor();

		UE_LOG(LogTemp, Log, TEXT("[Hiding][Server] %s left %s"), *GetNameSafe(Interactor), *GetName());
		return;
	}

	// 안에 누가 있을 때
	if (bCanSearch)
	{
		UE_LOG(LogTemp, Log, TEXT("[Hiding][Server] %s searched %s -> FOUND %s"),
			*GetNameSafe(Interactor), *GetName(), *GetNameSafe(HiddenActor));

		// 숨어 있던 사람이 도둑이면 즉시 체포
		if (bIgnoreRoleForTest || HasRole(HiddenActor, ECIPlayerRole::Thief))
		{
			ArrestHider(Interactor);
		}
	}
}

void ACIHidingFurniture::ArrestHider(AActor* Police)
{
	UE_LOG(LogTemp, Log, TEXT("[Hiding][Server] %s arrested %s at %s"),
		*GetNameSafe(Police), *GetNameSafe(HiddenActor), *GetName());

	// 가구를 비우기 전에 잡힌 도둑의 PlayerState를 먼저 저장
	APawn* FoundPawn = Cast<APawn>(HiddenActor);
	APlayerState* FoundThief = FoundPawn ? FoundPawn->GetPlayerState() : nullptr;

	// 가구 비우기
	HiddenActor = nullptr;
	OnRep_HiddenActor();

	// 추격 중인지 확인과 중복 처리 방지는 GameMode에서 함
	if (ACIGameModeBase* GM = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		const APawn* PolicePawn = Cast<APawn>(Police);
		GM->ReportHidingArrest(FoundThief, PolicePawn ? Cast<APlayerController>(PolicePawn->GetController()) : nullptr);
	}
}

void ACIHidingFurniture::OnRep_HiddenActor()
{
	UE_LOG(LogTemp, Log, TEXT("[Hiding][%s] %s hider = %s"),
		GetNetMode() == NM_DedicatedServer ? TEXT("Server") : TEXT("Client"), *GetName(), *GetNameSafe(HiddenActor));

	// 이전에 숨어 있던 캐릭터는 원래대로, 새로 숨은 캐릭터는 숨김 적용
	if (AActor* Previous = AppliedHider.Get())
	{
		ApplyHiddenState(Previous, false);
	}
	if (HiddenActor)
	{
		ApplyHiddenState(HiddenActor, true);
	}
	AppliedHider = HiddenActor;
}

void ACIHidingFurniture::ApplyHiddenState(AActor* Who, bool bHide)
{
	if (!IsValid(Who))
	{
		return;
	}

	// 숨김과 충돌 설정은 자동으로 모든 머신에 적용되지 않으므로, 서버와 클라이언트가 각자 적용
	Who->SetActorHiddenInGame(bHide);
	Who->SetActorEnableCollision(!bHide);

	// 숨어 있는 동안 이동 불가.
	if (const ACharacter* Character = Cast<ACharacter>(Who))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			if (bHide)
			{
				// 충돌이 꺼진 캐릭터가 바닥으로 떨어지지 않도록 중력을 끔
				if (Movement->GravityScale > 0.f)
				{
					SavedGravityScale = Movement->GravityScale;
				}
				Movement->StopMovementImmediately();
				Movement->GravityScale = 0.f;
				Movement->DisableMovement();
			}
			else
			{
				Movement->GravityScale = SavedGravityScale;
				Movement->SetMovementMode(MOVE_Walking);
			}
		}

		// 이동 입력 무시
		if (AController* Controller = Character->GetController())
		{
			Controller->SetIgnoreMoveInput(bHide);
		}
	}
}



void ACIHidingFurniture::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACIHidingFurniture, HiddenActor);
}
void ACIHidingFurniture::MulticastPlayHideSound_Implementation()
{
    // RepNotify와 분리해서 늦게 접속한 쪽에서 예전 은신음이 나지 않게 함
    UCIGameAudio::PlayHideAtLocation(this, GetActorLocation());
}
