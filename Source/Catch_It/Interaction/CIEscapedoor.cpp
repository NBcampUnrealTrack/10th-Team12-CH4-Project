#include "CIEscapeDoor.h"
#include "CIInventoryComponent.h"
#include "GameMode/CIGameModeBase.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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
	const UCIInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UCIInventoryComponent>() : nullptr;
	return Inventory && Inventory->HasKeys(3);

	// 머지 후에는 위 두 줄을 지우고 아래로 교체
	// const ACIGameStateBase* GS = World ? World->GetGameState<ACIGameStateBase>() : nullptr;
	// return GS && GS->HasEnoughKeys();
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

	// GameMode가 받아줄 조건이 아니면 사용 처리하지 않음
	const ACIGameStateBase* GS = GetWorld()->GetGameState<ACIGameStateBase>();
	if (!GS || GS->Phase != ECIMatchPhase::Chasing || !IsKeyConditionMet(GetWorld(), Interactor))
	{
		return;
	}

	bUsed = true;
	UE_LOG(LogTemp, Log, TEXT("[Escape][Server] %s used %s"), *GetNameSafe(Interactor), *GetName());

	// 게임모드에 탈출을 알림
	if (ACIGameModeBase* GM = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		GM->ReportEscape();
	}

	// 다른 곳에서 탈출 시점을 알고 싶을 때 바인딩 이벤트
	OnEscapeInteracted.Broadcast(Interactor);
}