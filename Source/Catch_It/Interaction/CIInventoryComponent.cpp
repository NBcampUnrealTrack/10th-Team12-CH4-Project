#include "CIInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Actor.h"
#include "CIFurniture.h"
#include "CIInteractionComponent.h"
#include "State/CIPlayerState.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameMode/CIGameModeBase.h"
#include "CIStatusEffectComponent.h"
#include "State/CIGameStateBase.h"

// 로그에 누가 출력했는지(서버/클라이언트)를 함께 찍어줌
static const TCHAR* GetNetRoleText(const UActorComponent* Comp)
{
	switch (Comp->GetNetMode())
	{
	case NM_DedicatedServer: return TEXT("Server");
	case NM_Client:          return TEXT("Client");
	default:                 return TEXT("Host/Standalone");
	}
}

UCIInventoryComponent::UCIInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UCIInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 컴포넌트가 사라질 때 대기 중인 타이머도 정리
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReplaceTimer);
		World->GetTimerManager().ClearTimer(ReplacementRangeTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool UCIInventoryComponent::IsItemAllowedForOwner(EItemType Item) const
{
	const EItemOwnerRole Allowed = GetItemOwnerRole(Item);
	if (Allowed == EItemOwnerRole::Both || bIgnoreRoleForTest)
	{
		return true;
	}

	// 캐릭터의 PlayerState에서 최종 역할을 읽음
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const ACIPlayerState* PS = Pawn ? Pawn->GetPlayerState<ACIPlayerState>() : nullptr;
	if (!PS)
	{
		return false;   // 역할을 모르면 역할이 지정된 아이템은 줄 수 없음
	}

	return (Allowed == EItemOwnerRole::Police && PS->PlayerRole == ECIPlayerRole::Police)
		|| (Allowed == EItemOwnerRole::Thief && PS->PlayerRole == ECIPlayerRole::Thief);
}

void UCIInventoryComponent::SetCurrentItem(EItemType NewItem)
{
	CurrentItem = NewItem;
	// 서버에서는 RepNotify가 자동 호출되지 않으므로 직접 호출
	OnRep_CurrentItem();
}

EAcquireResult UCIInventoryComponent::TryAcquireItem(EItemType NewItem, AActor* Source)
{
	// 유효한 아이템일 때만 처리(서버)
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || NewItem == EItemType::None)
	{
		return EAcquireResult::Rejected;
	}

	// 이 역할이 가질 수 없는 아이템이면 거절. 가구에 아이템이 남음
	if (!IsItemAllowedForOwner(NewItem))
	{
		return EAcquireResult::WrongRole;
	}

	// 열쇠는 슬롯 X 개수만
	if (NewItem == EItemType::Key)
	{
		AddKey(1);
		return EAcquireResult::KeyAdded;
	}

	// 교체 질문의 답을 아직 못 받았으면 새 아이템은 받지 X
	if (PendingItem != EItemType::None)
	{
		return EAcquireResult::Rejected;
	}

	// 같은 아이템을 이미 들고 있으면 교체도 습득도 불가. 주인에게만 알림
	if (CurrentItem == NewItem)
	{
		ClientNotifyAlreadyHave(NewItem);
		return EAcquireResult::AlreadyHave;
	}

	// 슬롯이 비어 있을시 자동 장착
	if (CurrentItem == EItemType::None)
	{
		SetCurrentItem(NewItem);
		return EAcquireResult::Equipped;
	}

	// 슬롯이 차 있으면 교체 답을 기다림. 아이템이 나온 가구도 함께 기억
	PendingItem = NewItem;
	PendingSource = Source;
	bReplacementHasSource = IsValid(Source);
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace pending: %s -> %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(CurrentItem), *UEnum::GetValueAsString(NewItem));

	// 주인 클라이언트에 교체 질문을 띄우라고 알림
	ClientRequestReplace(NewItem, CurrentItem, Source);

	// 가구 앞에서는 F를 누르거나 떠날 때까지 기다림. 출처 없는 디버그 지급만 기존 제한 시간을 씀
	if (bReplacementHasSource)
	{
		GetWorld()->GetTimerManager().SetTimer(ReplacementRangeTimer, this,
			&UCIInventoryComponent::CheckReplacementRange, .1f, true);
	}
	else if (ReplaceTimeout > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(
			ReplaceTimer, this, &UCIInventoryComponent::OnReplaceTimeout, ReplaceTimeout, false);
	}

	return EAcquireResult::AwaitingReplace;
}

void UCIInventoryComponent::AddKey(int32 Amount)
{
	// 0보다 큰 수일 때만 증가(서버)
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Amount <= 0)
	{
		return;
	}

	KeyCount += Amount;
	OnRep_KeyCount();

	// 게임모드에 열쇠 획득을 알림. 열쇠 하나당 한 번씩 호출 (서버. 로비 등 다른 게임모드에서는 nullptr)
	if (ACIGameModeBase* GM = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		for (int32 i = 0; i < Amount; ++i)
		{
			GM->ReportKeyCollected();
		}
	}
}

void UCIInventoryComponent::ClientRequestReplace_Implementation(EItemType NewItem, EItemType OldItem, AActor* Source)
{
	// 키 입력은 그대로 두고 HUD에 교체할 아이템만 알려줌
	bAwaitingReplacement = true;
	LocalReplacementSource = Source;
	LocalReplacementItem = NewItem;
	OnReplaceRequested.Broadcast(NewItem, OldItem);

	// 테스트로그
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace requested: %s -> %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(OldItem), *UEnum::GetValueAsString(NewItem));
}

void UCIInventoryComponent::ClientCancelReplace_Implementation()
{
	// 교체 완료나 취소를 받으면 F 안내도 지움
	bAwaitingReplacement = false;
	LocalReplacementSource.Reset();
	LocalReplacementItem = EItemType::None;
	OnReplaceCancelled.Broadcast();

	// 테스트 로그
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace prompt cleared"), GetNetRoleText(this));
}

void UCIInventoryComponent::OnReplaceTimeout()
{
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace timed out -> declined"), GetNetRoleText(this));

	// 플레이어 화면의 팝업을 닫도록 알리고, 거절로 처리 (가구 잠금도 이때 풀림)
	ServerRespondReplace_Implementation(false);
}

bool UCIInventoryComponent::IsReplacementSourceInRange() const
{
	if (!bReplacementHasSource) return true;
	const AActor* Owner = GetOwner();
	const UCIInteractionComponent* Interaction = Owner ? Owner->FindComponentByClass<UCIInteractionComponent>() : nullptr;
	return Interaction && Interaction->IsActorInInteractRange(PendingSource.Get());
}

void UCIInventoryComponent::CheckReplacementRange()
{
	if (PendingItem != EItemType::None && !IsReplacementSourceInRange())
	{
		ServerRespondReplace_Implementation(false);
	}
}

void UCIInventoryComponent::ServerRespondReplace_Implementation(bool bAccept)
{
	// 대기 중인 질문이 없으면 무시(서버)
	if (PendingItem == EItemType::None)
	{
		UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] respond ignored: nothing pending"), GetNetRoleText(this));
		return;
	}

	// 시간 제한 타이머 정리
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReplaceTimer);
		World->GetTimerManager().ClearTimer(ReplacementRangeTimer);
	}
	// 멀어진 뒤 늦게 도착한 F 요청으로 아이템을 얻지 못하게 서버에서도 다시 확인함
	bAccept = bAccept && IsReplacementSourceInRange() && IsItemAllowedForOwner(PendingItem);

	// 임시 보관 중이던 아이템과 출처 가구를 꺼내고 대기 상태 해제
	const EItemType NewItem = PendingItem;
	AActor* Source = PendingSource.Get();

	// 교체로 내놓게 되는 아이템. 질문 중에 아이템을 사용했다면 None
	const EItemType ReplacedItem = CurrentItem;

	PendingItem = EItemType::None;
	PendingSource.Reset();

	// 수락 시 기존 아이템을 새 아이템으로 교체
	if (bAccept)
	{
		SetCurrentItem(NewItem);
	}

	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace %s (new item: %s)"),
		GetNetRoleText(this), bAccept ? TEXT("ACCEPTED") : TEXT("DECLINED"), *UEnum::GetValueAsString(NewItem));

	// 결과를 가구에 알림. 수락이면 가구는 수색 완료, 거절이면 아이템이 남음
	if (ACIFurniture* Furniture = Cast<ACIFurniture>(Source))
	{
		Furniture->OnItemResolved(GetOwner(), bAccept, bAccept ? ReplacedItem : EItemType::None);
	}
	ClientCancelReplace();
}

void UCIInventoryComponent::ServerUseItem_Implementation(FVector_NetQuantizeNormal AimDirection)
{

	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] ServerUseItem received, current = %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(CurrentItem));

	// 사용할 아이템이 없으면 무시
	if (CurrentItem == EItemType::None)
	{
		return;
	}

	// 사용할 아이템을 기억해 두고 슬롯을 비움
	const EItemType Used = CurrentItem;
	SetCurrentItem(EItemType::None);

	// 조준 방향 정리. 길이를 1로 맞추고, 방향이 없으면 캐릭터의 앞쪽 방향을 사용
	FVector Dir = AimDirection.GetSafeNormal();
	if (Dir.IsNearlyZero() && GetOwner())
	{
		Dir = GetOwner()->GetActorForwardVector();
	}

	// 아이템 효과 적용
	ApplyItemEffect(Used, Dir);

	//테스트용 로그
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] used %s, dir = %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(Used), *Dir.ToString());
}

void UCIInventoryComponent::ServerDebugGiveItem_Implementation(EItemType Item)
{
	// 요청한 아이템을 바로 획득 처리
	// 테스트용 로그
	const EAcquireResult Result = TryAcquireItem(Item);
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] debug give %s -> %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(Item), *UEnum::GetValueAsString(Result));
}

void UCIInventoryComponent::OnRep_CurrentItem()
{
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] %s item = %s"),
		GetNetRoleText(this), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(CurrentItem));

	// HUD 아이템 칸 갱신용 이벤트
	OnItemChanged.Broadcast(CurrentItem);
}

void UCIInventoryComponent::OnRep_KeyCount()
{
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] %s keys = %d"),
		GetNetRoleText(this), *GetNameSafe(GetOwner()), KeyCount);

	// HUD 열쇠 표시 갱신용 이벤트
	OnKeyCountChanged.Broadcast(KeyCount);
}

void UCIInventoryComponent::ClientNotifyAlreadyHave_Implementation(EItemType Item)
{
	// 이 컴포넌트 주인의 클라이언트에서 실행됨. UI가 이 델리게이트를 받아 메시지를 띄움
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] already have %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(Item));
	OnAlreadyHave.Broadcast(Item);
}

void UCIInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// 본인에게만 복제
	DOREPLIFETIME_CONDITION(UCIInventoryComponent, CurrentItem, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UCIInventoryComponent, KeyCount, COND_OwnerOnly);
}

void UCIInventoryComponent::ApplyItemEffect(EItemType Item, const FVector& AimDir)
{
	AActor* Owner = GetOwner();
	UCIStatusEffectComponent* Effects = Owner ? Owner->FindComponentByClass<UCIStatusEffectComponent>() : nullptr;

	switch (Item)
	{
	case EItemType::EnergyDrink:
		if (Effects)
		{
			Effects->ApplySpeedBoost(EnergyDrinkSpeedMultiplier, EnergyDrinkDuration);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Inventory] %s has no CIStatusEffectComponent"), *GetNameSafe(Owner));
		}
		break;

	default:
		UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] effect not implemented: %s"),
			GetNetRoleText(this), *UEnum::GetValueAsString(Item));
		break;
	}
}

