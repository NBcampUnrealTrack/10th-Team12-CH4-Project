#include "CIInteractionComponent.h"
#include "CIEscapeDoor.h"
#include "CIInteractable.h"
#include "CIInventoryComponent.h"
#include "CISearchFurniture.h"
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
    // 서버에서 실행
    AActor* Owner = GetOwner();

    if (!IsValid(Owner))
    {
        return;
    }

    // 발견한 아이템이 있으면 이번 F 입력은 새 수색 대신 교체로 처리함
    if (UCIInventoryComponent* Inventory =
        Owner->FindComponentByClass<UCIInventoryComponent>();
        Inventory && Inventory->HasPendingReplacement())
    {
        Inventory->ServerRespondReplace(true);
        return;
    }

    // 기존 공통 상호작용 거리 사용
    TArray<FOverlapResult> Overlaps;

    FCollisionQueryParams Params(
        SCENE_QUERY_STAT(InteractFind),
        false,
        Owner
    );

    GetWorld()->OverlapMultiByChannel(
        Overlaps,
        Owner->GetActorLocation(),
        FQuat::Identity,
        InteractChannel,
        FCollisionShape::MakeSphere(InteractRange),
        Params
    );

    // 캐릭터의 정면 방향
    const FVector Origin = Owner->GetActorLocation();

    const FVector Forward =
        Owner->GetActorForwardVector().GetSafeNormal2D();

    // 수색 허용 각도 기준값
    const float MinDot = FMath::Cos(
        FMath::DegreesToRadians(SearchHalfAngle)
    );

    // 상호작용 대상과 이미 확인한 수색 가구 중 가장 가까운 것을 고름
    AActor* BestActor = nullptr;
    ICIInteractable* BestInteractable = nullptr;

    float BestDistSq = TNumericLimits<float>::Max();

    TSet<AActor*> CheckedActors;

    for (const FOverlapResult& Result : Overlaps)
    {
        AActor* Candidate = Result.GetActor();

        if (!IsValid(Candidate))
        {
            continue;
        }

        // 동일 액터 중복 검사 방지
        if (CheckedActors.Contains(Candidate))
        {
            continue;
        }

        CheckedActors.Add(Candidate);

        ICIInteractable* Interactable =
            Cast<ICIInteractable>(Candidate);

        if (!Interactable)
        {
            continue;
        }

        // 이미 본인이 수색한 가구는 후보에서 제외
        const ACISearchFurniture* Search =
            Cast<ACISearchFurniture>(Candidate);

        if (Search)
        {
            if (Search->WasSearchedBy(Owner))
            {
                continue;
            }

            // 수색 가구에만 정면 각도 판정 적용
            const FVector ToTarget =
                (Candidate->GetActorLocation() - Origin)
                .GetSafeNormal2D();

            if (!ToTarget.IsNearlyZero() &&
                !Forward.IsNearlyZero())
            {
                const float Dot =
                    FVector::DotProduct(Forward, ToTarget);

                if (Dot < MinDot)
                {
                    continue;
                }
            }
        }

        // 상호작용 불가능한 가구 제외
        if (!Interactable->CanInteract(Owner))
        {
            continue;
        }

        // 거리 계산
        const float DistSq = FVector::DistSquared(
            Origin,
            Candidate->GetActorLocation()
        );

        // 가장 가까운 가구 하나만 선택
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            BestActor = Candidate;
            BestInteractable = Interactable;
        }
    }

    if (!BestInteractable)
    {
        UE_LOG(LogTemp, Log,
            TEXT("[Interaction][Server] nothing to interact with in range"));

        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("[Interaction][Server] Selected: %s, Distance: %.2f"),
        *GetNameSafe(BestActor),
        FMath::Sqrt(BestDistSq)
    );

    ActiveEscapeDoor = Cast<ACIEscapeDoor>(BestActor);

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

void UCIInteractionComponent::ClientNotifyAlreadySearched_Implementation()
{
	UE_LOG(LogTemp, Log, TEXT("[InteractionUI] Already searched notice: %s"), *GetNameSafe(GetOwner()));
	// 서버 판정은 끝난 상태임. 여기서는 HUD가 구독한 알림 이벤트만 호출함
	OnAlreadySearched.Broadcast();
}

void UCIInteractionComponent::StopInteract()
{
	if (!IsLocallyControlledOwner())
	{
		return;
	}

	ServerStopInteract();
}

void UCIInteractionComponent::ServerStopInteract_Implementation()
{
	// F키를 놓으면 서버에서 진행 중인 탈출을 취소한다.
	if (ACIEscapeDoor* Door = ActiveEscapeDoor.Get())
	{
		Door->CancelEscapeHold(GetOwner());
	}

	ActiveEscapeDoor.Reset();
}