#include "CIVaultWindow.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "State/CIPlayerState.h"
#include "UObject/ConstructorHelpers.h"

ACIVaultWindow::ACIVaultWindow()
{
    // 창턱은 둘 다 막음. 도둑만 서버 판정 후 반대편으로 이동
    Sill = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sill"));
    SetRootComponent(Sill);
    Sill->SetCollisionProfileName(TEXT("BlockAll"));
    Sill->SetGenerateOverlapEvents(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded())
    {
        Sill->SetStaticMesh(Cube.Object);
    }
    Sill->OnComponentHit.AddDynamic(this, &ACIVaultWindow::HandleSillHit);
}

void ACIVaultWindow::HandleSillHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
    // 호스트와 클라이언트 위치가 어긋나지 않게 서버에서만 판정
    if (!HasAuthority())
    {
        return;
    }

    ACharacter* Character = Cast<ACharacter>(OtherActor);
    // 서버에서 확정한 역할이랑 캐릭터 캡슐 충돌 확인
    const ACIPlayerState* State = Character ? Character->GetPlayerState<ACIPlayerState>() : nullptr;
    if (!State || State->PlayerRole != ECIPlayerRole::Thief || OtherComponent != Character->GetCapsuleComponent())
    {
        return;
    }

    // 옆면에 스치면 안 넘음. 창턱 앞뒤로 닿았을 때만 넘음
    const FVector Across = GetActorRightVector();
    if (FMath::Abs(FVector::DotProduct(Across, Hit.ImpactNormal)) < 0.65)
    {
        return;
    }

    const FVector Origin = GetActorLocation();
    // 캐릭터가 서 있는 쪽을 보고 반대편 착지점 계산
    const double Side = FVector::DotProduct(Character->GetActorLocation() - Origin, Across);
    const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
    const FVector AcrossOffset = Across * (Side >= 0.0 ? -125.0 : 125.0);
    FVector Destination = Origin + AcrossOffset;
    Destination.Z = Character->GetActorLocation().Z;

    // 반대편에 벽이나 가구, 상대가 있으면 안 넘음
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(VaultWindowLanding), false, Character);
    if (GetWorld()->OverlapBlockingTestByProfile(Destination, Capsule->GetComponentQuat(),
        Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Params))
    {
        return;
    }

    Character->TeleportTo(Destination, Character->GetActorRotation());
}
