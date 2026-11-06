#include "CISearchFurniture.h"
#include "CIInventoryComponent.h"
#include "Net/UnrealNetwork.h"


EItemType ACISearchFurniture::DecideItem() const
{
	//랜덤 아이템 뽑기 함수와 연결
	return ItemToGive;
}

void ACISearchFurniture::Interact(AActor* Interactor)
{
	// 서버에서만 실행, 이미 수색했으면 무시
	if (!HasAuthority() || bSearched)
	{
		return;
	}

	// 상호작용한 플레이어의 인벤토리를 찾음
	UCIInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UCIInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		// 아이템을 줄 수 없으니 수색하지 않은 상태로 둠
		UE_LOG(LogTemp, Warning, TEXT("[Furniture][Server] %s: %s has no CIInventoryComponent"), *GetName(), *GetNameSafe(Interactor));
		return;
	}

	// 이번에 나올 아이템을 정하고 인벤토리에 넘긴다
	const EItemType Item = DecideItem();
	const EAcquireResult Result = Inventory->TryAcquireItem(Item, this);
	UE_LOG(LogTemp, Log, TEXT("[Furniture][Server] %s searched by %s -> item: %s, result: %s"),
		*GetName(), *GetNameSafe(Interactor), *UEnum::GetValueAsString(Item), *UEnum::GetValueAsString(Result));

	// 인벤토리 결과에 따른 수색 완료 여부
	switch (Result)
	{
	case EAcquireResult::Equipped:   // 슬롯 비어있을 시 자동 장착
	case EAcquireResult::KeyAdded:   // 열쇠 개수가 늘어남
		bSearched = true;
		OnRep_Searched(); // 서버에서 RepNotify 직접 호출
		break;

	case EAcquireResult::AwaitingReplace:
		// 교체 질문 UI와 연결해야함
		ReplacingActor = Interactor;
		break;

	default:
		// 답을 기다리는 중 / 아이템은 가구에 남아 있음
		break;
	}
}

void ACISearchFurniture::OnRep_Searched()
{
	UE_LOG(LogTemp, Log, TEXT("[Furniture][%s] %s searched = %d"),
		GetNetMode() == NM_DedicatedServer ? TEXT("Server") : TEXT("Client"), *GetName(), bSearched ? 1 : 0);

	// 테스트를 위한 임시 연출: 화면이 있는 쪽에서만 크기를 절반으로 줄임
	if (bSearched && GetNetMode() != NM_DedicatedServer)
	{
		SetActorScale3D(GetActorScale3D() * 0.5f);
	}
}

void ACISearchFurniture::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACISearchFurniture, bSearched);
}

bool ACISearchFurniture::CanInteract(AActor* Interactor) const
{
	// 수색 안 한 가구만 가능 누군가 교체 질문에 답하는 중이면 그 사람만 가능
	return !bSearched && (!ReplacingActor.IsValid() || ReplacingActor.Get() == Interactor);
}

void ACISearchFurniture::OnItemResolved(AActor* Taker, bool bAccepted)
{
	if (!HasAuthority())
	{
		return;
	}

	// 질문 끝났으면 잠금 해제
	ReplacingActor.Reset();

	// 수락했을 때만 수색 완료 거절하면 아이템이 가구에 남음
	if (bAccepted)
	{
		bSearched = true;
		OnRep_Searched();
	}
}