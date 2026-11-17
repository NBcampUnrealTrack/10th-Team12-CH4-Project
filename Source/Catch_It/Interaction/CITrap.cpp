#include "CITrap.h"
#include "CIStatusEffectComponent.h"
#include "State/CIPlayerState.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"

ACITrap::ACITrap()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
	SetRootComponent(TriggerSphere);
	TriggerSphere->InitSphereRadius(TriggerRadius);
	// 캐릭터와 겹치기만 하고 길막 안함
	TriggerSphere->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
	TriggerSphere->SetGenerateOverlapEvents(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(TriggerSphere);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 테스트용 임시 형태 동그란 발판
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
		Mesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.05f));
	}
}

void ACITrap::InitTrap(AActor* InPlacer, ECIPlayerRole InPlacerRole, bool bInIgnoreRole)
{
	Placer = InPlacer;
	PlacerRole = InPlacerRole;
	bIgnoreRole = bInIgnoreRole;
}

void ACITrap::BeginPlay()
{
	Super::BeginPlay();

	// 에디터에서 바꾼 반경 적용
	TriggerSphere->SetSphereRadius(TriggerRadius);

	if (!HasAuthority())
	{
		return;
	}

	TriggerSphere->OnComponentBeginOverlap.AddDynamic(this, &ACITrap::OnTriggerBeginOverlap);

	// 설치되는 순간 위에 있는 캐릭터 확인
	TArray<AActor*> Overlapping;
	TriggerSphere->GetOverlappingActors(Overlapping, APawn::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		TryTrigger(Actor);
	}
}

void ACITrap::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	TryTrigger(OtherActor);
}

bool ACITrap::IsValidVictim(const AActor* Other) const
{
	const APawn* Pawn = Cast<APawn>(Other);
	if (!Pawn || Pawn == Placer.Get())
	{
		return false;
	}

	// 테스트용 역할 무시
	if (bIgnoreRole)
	{
		return true;
	}

	// 설치한 플레이어와 다른 역할만
	const ACIPlayerState* PS = Pawn->GetPlayerState<ACIPlayerState>();
	if (!PS)
	{
		return false;
	}


	const ECIPlayerRole VictimRole = PS->PlayerRole;

	return (VictimRole == ECIPlayerRole::Police ||
		VictimRole == ECIPlayerRole::Thief)
		&& VictimRole != PlacerRole;
}

void ACITrap::TryTrigger(AActor* Other)
{
	if (!HasAuthority() || bTriggered || !IsValidVictim(Other))
	{
		return;
	}

	// 이동을 막을 방법이 없으면 작동시키지 않음
	UCIStatusEffectComponent* Status = Other->FindComponentByClass<UCIStatusEffectComponent>();
	if (!Status)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Trap][Server] %s has no CIStatusEffectComponent"), *GetNameSafe(Other));
		return;
	}

	bTriggered = true;
	UE_LOG(LogTemp, Log, TEXT("[Trap][Server] %s triggered %s -> rooted %.1fs"),
		*GetNameSafe(Other), *GetName(), RootDuration);

	// 이동 속도 배율을 0으로
	Status->ApplySpeedSlow(RootSpeedMultiplier, RootDuration);

	OnTrapTriggered.Broadcast(Other);

	// 발동과 동시에 소모
	Destroy();
}