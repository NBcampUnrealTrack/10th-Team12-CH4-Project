#include "UI/CIPoliceExitGate.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

ACIPoliceExitGate::ACIPoliceExitGate()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    Barrier = CreateDefaultSubobject<UBoxComponent>(TEXT("Barrier"));
    SetRootComponent(Barrier);
    Barrier->SetBoxExtent(FVector(16.f, 120.f, 150.f));
    Barrier->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Barrier->SetCollisionObjectType(ECC_WorldStatic);
    Barrier->SetCollisionResponseToAllChannels(ECR_Ignore);
    Barrier->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Barrier->SetGenerateOverlapEvents(false);
    Barrier->SetCanEverAffectNavigation(false);
    // 맵에 놓인 같은 출구가 서버/클라이언트에서 각각 이동 충돌을 처리함
}

void ACIPoliceExitGate::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const FVector Forward = GetActorForwardVector();
    for (TActorIterator<APawn> It(GetWorld()); It; ++It)
    {
        APawn* Pawn = *It;
        UCapsuleComponent* Capsule = Pawn->FindComponentByClass<UCapsuleComponent>();
        if (!Capsule) continue;
        const float Side = FVector::DotProduct(Pawn->GetActorLocation() - GetActorLocation(), Forward);
        if (!SeenPawns.Contains(Pawn))
        {
            SeenPawns.Add(Pawn);
            // 대기실 쪽에서 등장한 캐릭터만 충돌을 무시하고 밖으로 나갈 수 있음
            if (Side < 0.f) AllowedToExit.Add(Pawn);
        }
        // 캡슐 전체가 바깥으로 나온 뒤 차단함. 통과 중에 갑자기 막혀 끼지 않게 여유를 둠
        if (AllowedToExit.Contains(Pawn) && Side > Capsule->GetScaledCapsuleRadius() + 22.f)
            AllowedToExit.Remove(Pawn);
        Capsule->IgnoreActorWhenMoving(this, AllowedToExit.Contains(Pawn));
    }
}

void ACIPoliceExitGate::EndPlay(const EEndPlayReason::Type Reason)
{
    // 레벨 이동/PIE 종료 때 캡슐에 남아 있는 이동 무시 목록도 정리함
    for (const auto& WeakPawn : SeenPawns)
        if (APawn* Pawn = WeakPawn.Get())
            if (UCapsuleComponent* Capsule = Pawn->FindComponentByClass<UCapsuleComponent>()) Capsule->IgnoreActorWhenMoving(this, false);
    Super::EndPlay(Reason);
}
