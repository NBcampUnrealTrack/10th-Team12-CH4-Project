#include "CIInteractionComponent.h"
#include "CIInteractable.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Pawn.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Engine/World.h"
#include "TimerManager.h"

UCIInteractionComponent::UCIInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UCIInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	// InputComponent가 생길 때까지 0.2초마다 연결을 시도
	if (bBindDebugFKey && GetNetMode() != NM_DedicatedServer)
	{
		GetWorld()->GetTimerManager().SetTimer(
			DebugKeyTimer, this, &UCIInteractionComponent::TryBindDebugKey, 0.2f, true);
	}
}

void UCIInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DebugKeyTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool UCIInteractionComponent::IsLocallyControlledOwner() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled();
}

void UCIInteractionComponent::TryBindDebugKey()
{
	// 내가 조종하는 캐릭터이고, InputComponent가 준비됐을 때만 연결
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled() || !Pawn->InputComponent)
	{
		return;
	}

	Pawn->InputComponent->BindKey(EKeys::F, IE_Pressed, this, &UCIInteractionComponent::TryInteract);
	GetWorld()->GetTimerManager().ClearTimer(DebugKeyTimer); // 연결 완료, 타이머 종료
	UE_LOG(LogTemp, Log, TEXT("[Interaction] debug F key bound on %s"), *GetNameSafe(Pawn));
}

void UCIInteractionComponent::TryInteract()
{
	// 내가 조종하는 캐릭터에서만 입력을 처리
	if (!IsLocallyControlledOwner())
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Interaction] F pressed"));
	ServerInteract();
}

void UCIInteractionComponent::ServerInteract_Implementation()
{
	// 서버에서 실행.
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return;
	}

	// 캐릭터 중심 반경 안의 물체를 모두 조사
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(InteractFind), false, Owner); // 자기 자신은 제외
	GetWorld()->OverlapMultiByChannel(
		Overlaps, Owner->GetActorLocation(), FQuat::Identity, InteractChannel,
		FCollisionShape::MakeSphere(InteractRange), Params);

	// 상호작용 가능한 대상 중 가장 가까운 것을 고름
	AActor* BestActor = nullptr;
	ICIInteractable* BestInteractable = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* Candidate = Result.GetActor();

		// ICIInteractable을 구현한 액터인지 확인 (구현되지 않았을 시 nullptr)
		ICIInteractable* Interactable = Cast<ICIInteractable>(Candidate);
		if (!Interactable || !Interactable->CanInteract(Owner))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Owner->GetActorLocation(), Candidate->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestActor = Candidate;
			BestInteractable = Interactable;
		}
	}

	if (!BestInteractable)
	{
		UE_LOG(LogTemp, Log, TEXT("[Interaction][Server] nothing to interact with in range"));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Interaction][Server] %s -> Interact(%s)"), *GetNameSafe(Owner), *GetNameSafe(BestActor));
	BestInteractable->Interact(Owner);
}