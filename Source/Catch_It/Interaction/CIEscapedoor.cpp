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
	// TODO(임시): 팀 열쇠 머지 전까지 개인 열쇠 3개로 판정

	// [수정] 열쇠는 개인 소유가 아니라 팀 전체 소유이므로
	// 개인 인벤토리의 열쇠 개수는 확인하지 않는다.

	// const UCIInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UCIInventoryComponent>() : nullptr;
	// return Inventory && Inventory->HasKeys(3);

	// 머지 후에는 위 두 줄을 지우고 아래로 교체
	const ACIGameStateBase* GS = World ? World->GetGameState<ACIGameStateBase>() : nullptr;
	return GS && GS->HasEnoughKeys();

	// 박성빈 수정 함 2026/11/13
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

	GetWorldTimerManager().ClearTimer(EscapeHoldTimer);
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
	HoldingInteractor.Reset();

	// 서버에서 승리 처리
	if (ACIGameModeBase* GM =
		GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		bUsed = true;

		// 게임모드에 탈출을 알림
		GM->ReportEscape();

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