#include "CIEscapeDoor.h"
#include "Catch_ItCharacter.h"
#include "CIInteractionComponent.h"
#include "CIInventoryComponent.h"
#include "GameMode/CIGameModeBase.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"

// 이 캐릭터가 도둑인지 역할 확인
static bool IsThiefPawn(const AActor* Actor)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	const ACIPlayerState* PS = Pawn ? Pawn->GetPlayerState<ACIPlayerState>() : nullptr;
	return PS && PS->PlayerRole == ECIPlayerRole::Thief;
}


static bool IsKeyConditionMet(const UWorld* World, const AActor* Interactor)
{
	// 개인 열쇠 3개로 판정
	// const UCIInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UCIInventoryComponent>() : nullptr;
	// return Inventory && Inventory->HasKeys(3);

	// 팀 열쇠
	 const ACIGameStateBase* GS = World ? World->GetGameState<ACIGameStateBase>() : nullptr;
	 return GS && GS->HasEnoughKeys();
}


ACIEscapeDoor::ACIEscapeDoor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	// 테스트 기본 큐브
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
}

bool ACIEscapeDoor::CanInteract(AActor* Interactor) const
{
	if (bUsed || !IsValid(Interactor))
	{
		return false;
	}

	// 도둑만 이용 가능
	if (!bIgnoreRoleForTest && !IsThiefPawn(Interactor))
	{
		return false;
	}

	// 추격 중이고 열쇠 조건을 만족할 때만
	const ACIGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;
	return GS && GS->Phase == ECIMatchPhase::Chasing && IsKeyConditionMet(GetWorld(), Interactor);
}

void ACIEscapeDoor::Interact(AActor* Interactor)
{
	// 서버에서만 실행. 이미 사용된 탈출구면 무시
	if (!HasAuthority() || bUsed || !IsValid(Interactor))
	{
		return;
	}

	// 서버에서 역할, 열쇠, 게임 단계 등을 확인한다.
	if (!IsEscapeHoldValid(Interactor))
	{
		return;
	}

	// 이미 누군가 상호작용 중이라면 중복 실행 방지
	if (HoldingInteractor.IsValid())
	{
		return;
	}

	// 탈출 상호작용 시작
	HoldingInteractor = Interactor;
	EscapeHoldStartTime = GetWorld()->GetTimeSeconds();

	// 서버가 탈출 시작을 승인했으므로 애니메이션을 재생한다.
	if (ACatch_ItCharacter* Character =
		Cast<ACatch_ItCharacter>(Interactor))
	{
		Character->SetEscapeHoldAnimationFromServer(true);
	}
    // 승인된 시작 시각과 유지 시간을 도둑 본인 UI에만 알려줌
    if (UCIInteractionComponent* Interaction = Interactor->FindComponentByClass<UCIInteractionComponent>())
    {
        const ACIGameStateBase* State = GetWorld()->GetGameState<ACIGameStateBase>();
        const double ServerStart = State ? State->GetServerWorldTimeSeconds() : EscapeHoldStartTime;
        Interaction->NotifyEscapeHold(this, true, ServerStart, EscapeHoldDuration);
    }

	// 0.1초 간격으로 진행 상태와 조건을 확인한다.
	GetWorldTimerManager().SetTimer(
		EscapeHoldTimer,
		this,
		&ACIEscapeDoor::CheckEscapeHold,
		0.1f,
		true
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Escape] Hold Started - %s"),
		*GetNameSafe(Interactor)
	);
}

bool ACIEscapeDoor::IsEscapeHoldValid(AActor* Interactor) const
{
	if (!IsValid(Interactor) || !CanInteract(Interactor))
	{
		return false;
	}

	// 체력이 0인 캐릭터는 탈출할 수 없다.
	const ACatch_ItCharacter* Character =
		Cast<ACatch_ItCharacter>(Interactor);

	if (!Character || Character->IsOutOfHealth())
	{
		return false;
	}

	// 상호작용 범위를 벗어나지 않았는지 확인한다.
	const UCIInteractionComponent* Interaction =
		Character->FindComponentByClass<UCIInteractionComponent>();

	return Interaction &&
		Interaction->IsActorInInteractRange(this);
}

void ACIEscapeDoor::CancelEscapeHold(AActor* Interactor)
{
	if (!HasAuthority() || HoldingInteractor.Get() != Interactor)
	{
		return;
	}

	// 탈출이 취소되었으므로 애니메이션도 중단한다.
	if (ACatch_ItCharacter* Character =
		Cast<ACatch_ItCharacter>(Interactor))
	{
		Character->SetEscapeHoldAnimationFromServer(false);
	}

	GetWorldTimerManager().ClearTimer(EscapeHoldTimer);
    // 취소와 개방 완료 모두 진행 안내를 끝냄. 승패 판정은 아래 기존 흐름이 처리함
    if (IsValid(Interactor))
    {
        if (UCIInteractionComponent* Interaction = Interactor->FindComponentByClass<UCIInteractionComponent>())
            Interaction->NotifyEscapeHold(this, false, 0.0, 0.f);
    }
	HoldingInteractor.Reset();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Escape] Hold Canceled")
	);
}

void ACIEscapeDoor::CheckEscapeHold()
{
	AActor* Interactor = HoldingInteractor.Get();

	// 키를 누르는 도중 조건이 변경되면 취소한다.
	if (!IsEscapeHoldValid(Interactor))
	{
		CancelEscapeHold(Interactor);
		return;
	}

	const float ElapsedTime =
		GetWorld()->GetTimeSeconds() - EscapeHoldStartTime;

	// 아직 5초가 지나지 않았다면 계속 대기한다.
	if (ElapsedTime < EscapeHoldDuration)
	{
		return;
	}

	// 5초 유지 성공
	GetWorldTimerManager().ClearTimer(EscapeHoldTimer);
    // 취소와 개방 완료 모두 진행 안내를 끝냄. 승패 판정은 아래 기존 흐름이 처리함
    if (IsValid(Interactor))
    {
        if (UCIInteractionComponent* Interaction = Interactor->FindComponentByClass<UCIInteractionComponent>())
            Interaction->NotifyEscapeHold(this, false, 0.0, 0.f);
    }

	// 탈출이 완료되었으므로 캐릭터의 상호작용 애니메이션을 종료한다.
	if (ACatch_ItCharacter* Character =
		Cast<ACatch_ItCharacter>(Interactor))
	{
		Character->SetEscapeHoldAnimationFromServer(false);
	}

	HoldingInteractor.Reset();

	// 서버에서 승리 처리
	if (ACIGameModeBase* GM =
		GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		bUsed = true;

		// 게임모드에 어느 도둑이 탈출했는지 알림
		APawn* EscapedPawn = Cast<APawn>(Interactor);
		GM->ReportEscape(EscapedPawn ? EscapedPawn->GetPlayerState() : nullptr);

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Escape] Hold Completed - %s"),
			*GetNameSafe(Interactor)
		);

		// 다른 곳에서 탈출 시점을 알고 싶을 때 바인딩 이벤트
		OnEscapeInteracted.Broadcast(Interactor);
	}
}