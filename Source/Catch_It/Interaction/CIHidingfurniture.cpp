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
	// 서버에서만 체포를 처리한다.
	if (!HasAuthority() || !IsValid(HiddenActor))
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[Hiding][Server] %s arrested %s at %s"),
		*GetNameSafe(Police),
		*GetNameSafe(HiddenActor),
		*GetName()
	);

	// 은신을 해제하기 전에 체포된 도둑의 정보를 저장한다.
	APawn* FoundPawn = Cast<APawn>(HiddenActor);

	APlayerState* FoundThief =
		FoundPawn ? FoundPawn->GetPlayerState() : nullptr;

	ACatch_ItCharacter* ThiefCharacter =
		Cast<ACatch_ItCharacter>(HiddenActor);


	// 은신 상태 해제
	HiddenActor = nullptr;

	// 서버에서도 은신 해제 처리를 실행한다.
	OnRep_HiddenActor();

	// 은신 상태 변경을 클라이언트에 빠르게 전달한다.
	ForceNetUpdate();


	// 체포된 도둑의 체력을 0으로 변경
	if (IsValid(ThiefCharacter) &&
		!ThiefCharacter->IsOutOfHealth())
	{
		// 남은 체력만큼 피해를 적용하여 탈락시킨다.
		// 기존 체력 복제, 사망 애니메이션,
		// 이동 제한 및 충돌 해제 시스템을 재사용한다.
		ThiefCharacter->ApplyHealthDamage(
			ThiefCharacter->CurrentHealth
		);

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Hiding] Thief Eliminated - %s"),
			*GetNameSafe(ThiefCharacter)
		);
	}
	// 기존 GameMode 체포 결과 보고
	if (ACIGameModeBase* GM =
		GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		const APawn* PolicePawn = Cast<APawn>(Police);

		GM->ReportHidingArrest(
			FoundThief,
			PolicePawn
			? Cast<APlayerController>(PolicePawn->GetController())
			: nullptr
		);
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

	// Catch_It 캐릭터인지 확인한다.
	const ACatch_ItCharacter* CICharacter =
		Cast<ACatch_ItCharacter>(Who);

	// 이미 탈락한 캐릭터인지 확인한다.
	const bool bEliminated =
		CICharacter && CICharacter->IsOutOfHealth();
	
	// 캐릭터 표시 및 충돌 설정
	

	// 은신 중에는 숨기고, 은신 해제 시 다시 표시한다.
	Who->SetActorHiddenInGame(bHide);

	// 은신 중이거나 이미 탈락했다면 충돌을 활성화하지 않는다.
	Who->SetActorEnableCollision(!bHide && !bEliminated);

	// 이동 상태 설정
	if (ACharacter* Character = Cast<ACharacter>(Who))
	{
		if (UCharacterMovementComponent* Movement =
			Character->GetCharacterMovement())
		{
			if (bHide)
			{
				// 은신 중에는 중력을 제거한다.
				if (Movement->GravityScale > 0.0f)
				{
					SavedGravityScale = Movement->GravityScale;
				}

				Movement->StopMovementImmediately();
				Movement->GravityScale = 0.0f;
				Movement->DisableMovement();
			}
			else
			{
				// 은신 해제 시 원래 중력으로 복구한다.
				Movement->GravityScale = SavedGravityScale;

				if (bEliminated)
				{
					// 탈락한 캐릭터는 이동을 다시 활성화하지 않는다.
					Movement->StopMovementImmediately();
					Movement->DisableMovement();
				}
				else
				{
					// 살아 있는 캐릭터만 정상 이동으로 복귀한다.
					Movement->SetMovementMode(MOVE_Walking);
				}
			}
		}
		// 이동 입력 설정
		if (AController* Controller = Character->GetController())
		{
			if (bHide)
			{
				// 은신 중에는 이동 입력을 무시한다.
				Controller->SetIgnoreMoveInput(true);
			}
			else if (!bEliminated)
			{
				// 살아 있는 캐릭터만 이동 입력 제한을 해제한다.
				Controller->SetIgnoreMoveInput(false);
			}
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
