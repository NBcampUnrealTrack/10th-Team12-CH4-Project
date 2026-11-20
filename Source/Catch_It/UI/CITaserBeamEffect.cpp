#include "UI/CITaserBeamEffect.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ACITaserBeamEffect::ACITaserBeamEffect()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(false);
    SetNetUpdateFrequency(60.f);
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Core = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Core"));
    Arcs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Arcs"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Chanho/UI/Effects/M_TaserElectric.M_TaserElectric"));
    for (UInstancedStaticMeshComponent* Mesh : { Core.Get(), Arcs.Get() })
    {
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetStaticMesh(Cylinder.Object);
        Mesh->SetMaterial(0, Glow.Object);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCastShadow(false);
        Mesh->SetCanEverAffectNavigation(false);
    }
}

ACITaserBeamEffect* ACITaserBeamEffect::SpawnBeam(UObject* Context, FVector Start, FVector End, bool bHit)
{
    UWorld* World = Context ? Context->GetWorld() : nullptr;
    // 연출도 서버에서 한 번만 생성함. 클라이언트는 복제된 양 끝점을 사용함
    if (!World || World->GetNetMode() == NM_Client || Start.Equals(End, .1f)) return nullptr;
    const FTransform Transform(FRotator::ZeroRotator, Start);
    ACITaserBeamEffect* Effect = World->SpawnActorDeferred<ACITaserBeamEffect>(
        StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Effect) return nullptr;
    Effect->BeamStart = Start;
    Effect->BeamEnd = End;
    Effect->bImpact = bHit;
    UGameplayStatics::FinishSpawningActor(Effect, Transform);
    return Effect;
}

void ACITaserBeamEffect::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ACITaserBeamEffect, BeamStart, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ACITaserBeamEffect, BeamEnd, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ACITaserBeamEffect, bImpact, COND_InitialOnly);
}

void ACITaserBeamEffect::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority()) SetLifeSpan(Duration + .15f);
    if (GetNetMode() == NM_DedicatedServer)
    {
        SetActorTickEnabled(false);
        return;
    }
    CoreMaterial = Core->CreateDynamicMaterialInstance(0);
    ArcMaterial = Arcs->CreateDynamicMaterialInstance(0);
    if (CoreMaterial) CoreMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(.65f, .9f, 1.f));
    if (ArcMaterial) ArcMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(.015f, .25f, 1.f));
    RebuildBolts();
}

void ACITaserBeamEffect::AddSegment(UInstancedStaticMeshComponent* Mesh, const FVector& A, const FVector& B, float Radius)
{
    const FVector Delta = B - A;
    if (Delta.IsNearlyZero()) return;
    // 원기둥 기본 크기는 지름/높이 100cm임. 월드 좌표로 넣어 캐릭터 이동에 따라 늘어나지 않게 함
    Mesh->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Delta).ToQuat(),
        (A + B) * .5f, FVector(Radius / 50.f, Radius / 50.f, Delta.Size() / 100.f)), true);
}

void ACITaserBeamEffect::RebuildBolts()
{
    Core->ClearInstances();
    Arcs->ClearInstances();
    const FVector Start = BeamStart, End = BeamEnd;
    const FVector Axis = (End - Start).GetSafeNormal();
    FVector Side, Up;
    Axis.FindBestAxisVectors(Side, Up);
    const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Distance(Start, End) / 22.f), 2, 24);
    const float Fade = FMath::Clamp((Duration - Age) / .15f, 0.f, 1.f);
    // 밝은 중심 줄기와 푸른 잔전류 두 가닥을 함께 깜빡임. 양 끝은 판정 위치에 고정함
    for (int32 Strand = 0; Strand < 3; ++Strand)
    {
        FVector Previous = Start;
        for (int32 Index = 1; Index <= Steps; ++Index)
        {
            const float T = static_cast<float>(Index) / Steps;
            const float Spread = FMath::Sin(PI * T) * (Strand == 0 ? 5.f : 14.f);
            const FVector Point = FMath::Lerp(Start, End, T) +
                Side * FMath::FRandRange(-Spread, Spread) + Up * FMath::FRandRange(-Spread, Spread);
            AddSegment(Strand == 0 ? Core.Get() : Arcs.Get(), Previous, Point,
                (Strand == 0 ? 1.65f : .85f) * Fade);
            Previous = Point;
        }
    }
    // 발사점의 작은 방전과 명중점의 짧은 불꽃도 같은 무충돌 메시로 표현함
    for (int32 Index = 0; Index < 8; ++Index)
    {
        const float Angle = Index * PI / 4.f + Age * 12.f;
        const FVector Ray = Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
        AddSegment(Arcs, Start, Start + Ray * FMath::FRandRange(7.f, 13.f), .85f * Fade);
        if (bImpact) AddSegment(Arcs, End, End + Ray * FMath::FRandRange(10.f, 21.f), 1.f * Fade);
    }
}

void ACITaserBeamEffect::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    if (Age >= Duration)
    {
        Core->SetVisibility(false);
        Arcs->SetVisibility(false);
        SetActorTickEnabled(false);
        return;
    }
    if (Age >= NextJitterTime)
    {
        NextJitterTime = Age + .035f;
        RebuildBolts();
    }
    const float Brightness = FMath::Clamp((Duration - Age) / .15f, 0.f, 1.f) * FMath::FRandRange(2.5f, 4.5f);
    if (CoreMaterial) CoreMaterial->SetScalarParameterValue(TEXT("Strength"), Brightness);
    if (ArcMaterial) ArcMaterial->SetScalarParameterValue(TEXT("Strength"), Brightness);
}
