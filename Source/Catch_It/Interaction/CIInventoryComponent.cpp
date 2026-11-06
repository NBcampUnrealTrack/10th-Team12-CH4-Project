#include "CIInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Actor.h"
#include "CIFurniture.h"
#include "State/CIPlayerState.h"
#include "GameFramework/Pawn.h"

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

	// 슬롯이 비어 있을시 자동 장착
	if (CurrentItem == EItemType::None)
	{
		SetCurrentItem(NewItem);
		return EAcquireResult::Equipped;
	}

	// 슬롯이 차 있으면 교체 답을 기다림. 아이템이 나온 가구도 함께 기억
	PendingItem = NewItem;
	PendingSource = Source;
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace pending: %s -> %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(CurrentItem), *UEnum::GetValueAsString(NewItem));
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
}

void UCIInventoryComponent::ServerRespondReplace_Implementation(bool bAccept)
{
	// 대기 중인 질문이 없으면 무시(서버)
	if (PendingItem == EItemType::None)
	{
		UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] respond ignored: nothing pending"), GetNetRoleText(this));
		return;
	}
	// 임시 보관 중이던 아이템과 출처 가구를 꺼내고 대기 상태 해제
	const EItemType NewItem = PendingItem;
	AActor* Source = PendingSource.Get();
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
		Furniture->OnItemResolved(GetOwner(), bAccept);
	}
}

void UCIInventoryComponent::ServerUseItem_Implementation(FVector_NetQuantizeNormal AimDirection)
{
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
}
 
void UCIInventoryComponent::OnRep_KeyCount()
{
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] %s keys = %d"),
		GetNetRoleText(this), *GetNameSafe(GetOwner()), KeyCount);
}

void UCIInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// 본인에게만 복제
	DOREPLIFETIME_CONDITION(UCIInventoryComponent, CurrentItem, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UCIInventoryComponent, KeyCount, COND_OwnerOnly);
}