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
#include "State/CIGameStateBase.h"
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

    bEscapeUILocallyCancelled = false;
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

        // 완료한 가구도 정면/거리로 고른 뒤 재수색 안내만 보냄
        const ACISearchFurniture* Search =
            Cast<ACISearchFurniture>(Candidate);

        if (Search)
        {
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
        if (!(Search && Search->WasSearchedBy(Owner)) && !Interactable->CanInteract(Owner))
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

    // 완료 가구에는 실제 수색 대신 본인 화면에 안내만 띄움
    if (const ACISearchFurniture* Search = Cast<ACISearchFurniture>(BestActor);
        Search && Search->WasSearchedBy(Owner))
    {
        ClientNotifyAlreadySearched();
        return;
    }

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

    // 키를 놓은 화면에서는 서버 응답을 기다리지 않고 바부터 지움
    bEscapeUILocallyCancelled = true;
    PresentedEscapeDoor.Reset();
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
void UCIInteractionComponent::NotifyEscapeHold(ACIEscapeDoor* Door, bool bHolding, double ServerStartTime, float Duration)
{
    if (!GetOwner() || !GetOwner()->HasAuthority()) return;
    ClientSetEscapeHold(Door, bHolding, ServerStartTime, Duration);
}

void UCIInteractionComponent::ClientSetEscapeHold_Implementation(ACIEscapeDoor* Door, bool bHolding, double ServerStartTime, float Duration)
{
    // 시작 응답이 늦게 와도 이미 키를 놓았다면 안내를 다시 켜지 않음
    if (bHolding && bEscapeUILocallyCancelled) return;
    PresentedEscapeDoor = bHolding ? Door : nullptr;
    PresentedEscapeStart = ServerStartTime;
    PresentedEscapeDuration = Duration;
}

bool UCIInteractionComponent::GetEscapeHoldUI(float& Remaining, float& Duration) const
{
    Remaining = 0.f;
    Duration = PresentedEscapeDuration;
    const ACIGameStateBase* State = GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;
    // 범위 밖, 취소, 경기 종료 때는 지난 바가 남지 않게 함
    if (bEscapeUILocallyCancelled || !PresentedEscapeDoor.IsValid() || Duration <= 0.f ||
        !State || State->Phase != ECIMatchPhase::Chasing ||
        !IsActorInInteractRange(PresentedEscapeDoor.Get())) return false;
    Remaining = FMath::Clamp(static_cast<float>(PresentedEscapeStart + Duration - State->GetServerWorldTimeSeconds()), 0.f, Duration);
    return true;
}
