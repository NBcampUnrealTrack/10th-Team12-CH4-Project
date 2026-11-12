#include "CIPushDoor.h"
#include "UI/CIGameAudio.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ACIPushDoor::ACIPushDoor()
{
    bReplicates = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    Frame = CreateDefaultSubobject<USceneComponent>(TEXT("Frame"));
    SetRootComponent(Frame);

    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
    Hinge->SetupAttachment(Frame);

    DoorLeaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorLeaf"));
    DoorLeaf->SetupAttachment(Hinge);
    DoorLeaf->SetMobility(EComponentMobility::Movable);
    DoorLeaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    DoorLeaf->SetGenerateOverlapEvents(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultDoorMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (DefaultDoorMesh.Succeeded())
    {
        DoorLeaf->SetStaticMesh(DefaultDoorMesh.Object);
    }

    // Actor 원점이 경첩 위치. 닫힌 문짝은 로컬 +X 방향
    DoorLeaf->SetRelativeLocation(FVector(72.5f, 0.0f, 72.5f));
    DoorLeaf->SetRelativeScale3D(FVector(1.45f, 0.08f, 1.45f));
    DoorLeaf->OnComponentHit.AddDynamic(this, &ACIPushDoor::HandleDoorHit);
}

void ACIPushDoor::HandleDoorHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
    if (!HasAuthority() || DoorState != 0)
    {
        return;
    }

    const ACharacter* Character = Cast<ACharacter>(OtherActor);
    if (!Character || !Character->IsPlayerControlled() || OtherComponent != Character->GetCapsuleComponent())
    {
        return;
    }

    // 플레이어가 서 있는 쪽 반대로 문을 엶
    const FVector LocalPosition = Frame->GetComponentTransform().InverseTransformPosition(Character->GetActorLocation());
    SetDoorState(LocalPosition.Y >= 0.0f ? -1 : 1);
}

void ACIPushDoor::SetDoorState(int8 NewState)
{
    const int8 PreviousState = DoorState;
    DoorState = NewState;
    OnRep_DoorState();
    // RepNotify에서는 소리를 내지 않음. 서버와 클라이언트에서 두 번 나는 걸 막음
    // 열림은 움직이기 시작할 때, 닫힘은 충돌까지 복구된 뒤 한 번만 재생함
    if (FMath::Abs(NewState) == 1 && PreviousState != NewState)
        MulticastPlayDoorSound(true);
    // 닫는 중에는 재생하지 않음. 문턱 때문에 다시 열리면 닫힘 소리가 나면 안 됨
    else if (NewState == 0 && PreviousState != 0)
        MulticastPlayDoorSound(false);
    ForceNetUpdate();
}

void ACIPushDoor::OnRep_DoorState()
{
    const bool bClosed = DoorState == 0;
    if (bClosed)
    {
        Hinge->SetRelativeRotation(FRotator::ZeroRotator);
    }

    // 완전히 닫혔을 때만 플레이어를 막음. 시야 판정 설정은 그대로
    DoorLeaf->SetCollisionResponseToChannel(ECC_Pawn, bClosed ? ECR_Block : ECR_Ignore);
    SetActorTickEnabled(!bClosed);
}

bool ACIPushDoor::IsDoorwayOccupied() const
{
    const UStaticMesh* Mesh = DoorLeaf->GetStaticMesh();
    if (!Mesh)
    {
        return false;
    }

    // 현재 문짝 크기와 방향으로 닫혔을 때 차지할 영역 계산
    FTransform ClosedHinge = Hinge->GetRelativeTransform();
    ClosedHinge.SetRotation(FQuat::Identity);
    const FTransform ClosedLeaf = DoorLeaf->GetRelativeTransform() * ClosedHinge * Frame->GetComponentTransform();
    const FBox MeshBounds = Mesh->GetBoundingBox();
    const FVector Center = ClosedLeaf.TransformPosition(MeshBounds.GetCenter());
    const FVector Extent = MeshBounds.GetExtent() * ClosedLeaf.GetScale3D().GetAbs() + FVector(8.0f);
    const FCollisionObjectQueryParams Pawns(ECC_Pawn);
    const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PushDoorClose), false, this);
    return GetWorld()->OverlapAnyTestByObjectType(
        Center, ClosedLeaf.GetRotation(), Pawns, FCollisionShape::MakeBox(Extent), QueryParams);
}

void ACIPushDoor::ScheduleClose(float Delay)
{
    GetWorldTimerManager().SetTimer(AutoCloseTimer, this, &ACIPushDoor::TryClose, Delay, false);
}

void ACIPushDoor::TryClose()
{
    // 문턱에 누가 서 있으면 잠깐 기다렸다 다시 확인
    if (IsDoorwayOccupied())
    {
        ScheduleClose(0.25f);
        return;
    }

    SetDoorState(DoorState * 2);
}

void ACIPushDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const bool bClosing = FMath::Abs(DoorState) == 2;
    const float TargetYaw = bClosing ? 0.0f : OpenAngle * DoorState;
    const float NextYaw = FMath::FInterpConstantTo(Hinge->GetRelativeRotation().Yaw, TargetYaw, DeltaSeconds, SwingSpeed);
    Hinge->SetRelativeRotation(FRotator(0.0f, NextYaw, 0.0f));

    if (!FMath::IsNearlyEqual(NextYaw, TargetYaw))
    {
        return;
    }

    SetActorTickEnabled(false);
    if (!HasAuthority())
    {
        return;
    }

    if (bClosing)
    {
        // 닫히는 중에 문턱으로 들어오면 충돌 켜기 전에 다시 엶
        SetDoorState(IsDoorwayOccupied() ? DoorState / 2 : 0);
    }
    else
    {
        ScheduleClose(FMath::Max(AutoCloseDelay, 0.1f));
    }
}

void ACIPushDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACIPushDoor, DoorState);
}



void ACIPushDoor::MulticastPlayDoorSound_Implementation(bool bOpening)
{
    // 문짝 중심에서 재생해서 양쪽 방에 같은 위치로 들리게 함
    UCIGameAudio::PlayDoorAtLocation(this, DoorLeaf->Bounds.Origin, bOpening);
}
