#include "UI/CIRandomExitPoint.h"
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
    // 문 충돌은 유지함. 열쇠 확인과 문 개방은 탈출 상호작용 담당 액터에서 처리해야 함
    OnSelectionChanged.Broadcast(bSelected);
}

void ACIRandomExitPoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACIRandomExitPoint, bSelected);
    DOREPLIFETIME(ACIRandomExitPoint, SelectionRevision);
}
