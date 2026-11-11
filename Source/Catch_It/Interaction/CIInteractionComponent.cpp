#include "CIInteractionComponent.h"
#include "CIInteractable.h"
#include "CIInventoryComponent.h"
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

bool UCIInteractionComponent::IsLocallyControlledOwner() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled();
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

	// 발견한 아이템이 있으면 이번 F 입력은 새 수색 대신 교체로 처리함
	if (UCIInventoryComponent* Inventory = Owner->FindComponentByClass<UCIInventoryComponent>();
		Inventory && Inventory->HasPendingReplacement())
	{
		Inventory->ServerRespondReplace(true);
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

bool UCIInteractionComponent::IsActorInInteractRange(const AActor* Target) const
{
	const AActor* Owner = GetOwner();
	if (!IsValid(Owner) || !IsValid(Target) || !GetWorld()) return false;
	// 중심 거리만 재면 큰 가구 앞에서도 취소될 수 있어서 수색과 같은 겹침 검사를 씀
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ReplaceItemRange), false, Owner);
	GetWorld()->OverlapMultiByChannel(Overlaps, Owner->GetActorLocation(), FQuat::Identity,
		InteractChannel, FCollisionShape::MakeSphere(InteractRange), Params);
	return Overlaps.ContainsByPredicate([Target](const FOverlapResult& Result)
	{
		return Result.GetActor() == Target;
	});
}
