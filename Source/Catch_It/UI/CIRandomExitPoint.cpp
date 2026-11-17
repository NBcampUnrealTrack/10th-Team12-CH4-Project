#include "UI/CIRandomExitPoint.h"
#include "State/CIGameStateBase.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ACIRandomExitPoint::ACIRandomExitPoint()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    // 부모의 테스트 큐브는 숨기고, 기존 맵의 문 패널로 감지/충돌을 유지함
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetStaticMesh(nullptr);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetVisibility(false);
    Mesh->SetHiddenInGame(true);
    DoorPanel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorPanel"));
    DoorPanel->SetupAttachment(RootComponent);
    DoorPanel->SetRelativeLocation(FVector(0,0,75));
    DoorPanel->SetRelativeScale3D(FVector(2.0,0.38,1.5));
    DoorPanel->SetCollisionProfileName(TEXT("BlockAll"));
    DoorPanel->CanCharacterStepUpOn = ECB_No;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) DoorPanel->SetStaticMesh(Cube.Object);
    ExitLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ExitLabel"));
    ExitLabel->SetupAttachment(RootComponent);
    ExitLabel->SetRelativeLocation(FVector(0,-25,135));
    ExitLabel->SetRelativeRotation(FRotator(0,-90,0));
    ExitLabel->SetHorizontalAlignment(EHTA_Center);
    ExitLabel->SetWorldSize(35);
    ExitLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ExitLabel->SetText(FText::FromString(TEXT("EXIT ?")));
}

void ACIRandomExitPoint::BeginPlay()
{
    Super::BeginPlay();
    OnRep_Selection();
}

void ACIRandomExitPoint::SetSelected(bool bActive)
{
    if (!HasAuthority()) return;
    bSelected = bActive;
    SelectionRevision = 1;
    // [탈출구 디버그] 서버에서 어떤 탈출구를 선택했는지 확인
    UE_LOG(
        LogTemp,
        Warning,
        TEXT("[ExitDebug] SetSelected - Exit=%s / Active=%d"),
        *GetName(),
        bSelected ? 1 : 0
    );
    OnRep_Selection();
    ForceNetUpdate();
}

void ACIRandomExitPoint::OnRep_Selection()
{
    bAppliedSelection = SelectionRevision > 0;
    Tags.Remove(TEXT("ActiveExit"));
    Tags.Remove(TEXT("InactiveExit"));
    // 전용 서버는 표시용 컴포넌트가 빠질 수 있음. 선택 상태 처리는 그대로 진행함
    const bool bCanShowLabel = GetNetMode() != NM_DedicatedServer && IsValid(ExitLabel);
    if (!bAppliedSelection)
    {
        if (bCanShowLabel) ExitLabel->SetText(FText::GetEmpty());
        return;
    }
    Tags.AddUnique(bSelected ? FName(TEXT("ActiveExit")) : FName(TEXT("InactiveExit")));
    if (bCanShowLabel)
    {
        ExitLabel->SetText(FText::FromString(bSelected ? TEXT("EXIT") : TEXT("CLOSED")));
        ExitLabel->SetTextRenderColor(bSelected ? FColor(80,230,155) : FColor(135,135,135));
    }
    // 문 충돌은 유지함. 활성 출입구의 F 입력은 부모 탈출 액터로 전달됨
    OnSelectionChanged.Broadcast(bSelected);
}

void ACIRandomExitPoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACIRandomExitPoint, bSelected);
    DOREPLIFETIME(ACIRandomExitPoint, SelectionRevision);
}

bool ACIRandomExitPoint::CanInteract(AActor* Interactor) const
{
    const ACIGameStateBase* MatchState = GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;
    // GameMode가 실제로 탈출을 받아줄 때만 안내함. 열쇠 집계가 안 맞아도 문을 사용 처리하지 않음
    return IsActiveExit() && Super::CanInteract(Interactor) && MatchState && MatchState->HasEnoughKeys();
}

void ACIRandomExitPoint::Interact(AActor* Interactor)
{
    // UI에서 보인 조건을 서버에서도 다시 확인한 뒤 기존 탈출 판정으로 넘김
    if (!HasAuthority() || !CanInteract(Interactor)) return;
    Super::Interact(Interactor);
}
