#include "CISearchFurniture.h"
#include "UI/CIGameAudio.h"
#include "Catch_ItCharacter.h"
#include "CIInventoryComponent.h"
#include "Net/UnrealNetwork.h"


EItemType ACISearchFurniture::DecideItem() const
{
	//랜덤 아이템 뽑기 함수와 연결
	// 옛 연막탄 보상이 남은 가구는 빈 가구로 처리함
	return IsValidCIItemType(ItemToGive) ? ItemToGive : EItemType::None;
}

void ACISearchFurniture::Interact(AActor* Interactor)
{


	UE_LOG(LogTemp, Error,
		TEXT("[Furniture][Interact CALL] Actor=%s, Address=%p, Interactor=%s"),
		*GetName(),
		this,
		*GetNameSafe(Interactor));


	// 서버에서만 실행, 이미 수색했으면 무시
	if (!HasAuthority() || WasSearchedBy(Interactor))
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

	// 첫 수색만 주변에 알림. 재수색/교체 확인 입력에서는 다시 재생하지 않음
	if (!SearchSoundPlayedFor.Contains(Interactor))
	{
		SearchSoundPlayedFor.Add(Interactor);

		// 기존 가구 수색 소리 유지
		MulticastPlaySearchSound();

		// 서버가 수색을 허용한 캐릭터에게 수색 애니메이션 재생
		if (ACatch_ItCharacter* Character =
			Cast<ACatch_ItCharacter>(Interactor))
		{
			Character->PlaySearchAnimationFromServer();
		}
	}

	// 가구 안의 아이템은 처음 열 때 한 번만 정하고, 이후에는 가구가 기억한 것을 씀
	if (!bContentDecided)
	{
		StoredItem = DecideItem();
		bContentDecided = true;
	}

	const EItemType Item = StoredItem;

	// 빈 가구도 확인은 끝난 상태임. 다음 F 입력부터 이미 수색한 가구 안내가 뜸
	if (Item == EItemType::None)
	{
		bSearched = true;
		OnRep_Searched();
		return;
	}

	const EAcquireResult Result = Inventory->TryAcquireItem(Item, this);
	UE_LOG(LogTemp, Log, TEXT("[Furniture][Server] %s searched by %s -> item: %s, result: %s"),
		*GetName(), *GetNameSafe(Interactor), *UEnum::GetValueAsString(Item), *UEnum::GetValueAsString(Result));

	// 인벤토리 결과에 따른 처리
	switch (Result)
	{
	case EAcquireResult::Equipped:   // 슬롯 비어있을 시 자동 장착
	case EAcquireResult::KeyAdded:   // 열쇠 개수가 늘어남
		StoredItem = EItemType::None;   // 가구가 비었음
		bSearched = true;
		OnRep_Searched(); // 서버에서 RepNotify 직접 호출
		break;

	case EAcquireResult::WrongRole:
		// 도둑이 경찰 아이템을 확인해도 없애지 않음. 이 캐릭터의 재수색 안내만 남김
		SearchedWithoutRewardActors.Add(Interactor);
		break;

	case EAcquireResult::AwaitingReplace:
		// 교체 질문에 답할 때까지 이 플레이어만 접근 가능하게 잠금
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

	// 수색 완료 여부만 갱신함. 메시 크기와 충돌은 서버/클라이언트 모두 그대로 유지함
}

void ACISearchFurniture::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACISearchFurniture, bSearched);
	DOREPLIFETIME(ACISearchFurniture, SearchedWithoutRewardActors);
	DOREPLIFETIME(ACISearchFurniture, ReplacingActor);
}

bool ACISearchFurniture::WasSearchedBy(AActor* Interactor) const
{
	// 전체 수색 완료와 역할이 안 맞아 개인적으로 확인만 한 경우를 함께 확인함
	return bSearched || (IsValid(Interactor) && SearchedWithoutRewardActors.Contains(Interactor));
}

bool ACISearchFurniture::CanInteract(AActor* Interactor) const
{
	// 수색 안 한 가구만 가능 누군가 교체 질문에 답하는 중이면 그 사람만 가능
	return !WasSearchedBy(Interactor) && (!ReplacingActor.IsValid() || ReplacingActor.Get() == Interactor);
}

void ACISearchFurniture::OnItemResolved(AActor* Taker, bool bAccepted, EItemType ReplacedItem)
{
	if (!HasAuthority())
	{
		return;
	}

	// 질문 끝났으면 잠금 해제
	ReplacingActor.Reset();

	// 거절하면 양쪽 모두 그대로
	if (!bAccepted)
	{
		return;
	}

	// 수락: 플레이어가 내놓은 아이템이 가구 안으로 들어감 (맞바꿈)
	StoredItem = ReplacedItem;
	UE_LOG(LogTemp, Log, TEXT("[Furniture][Server] %s swapped: now holds %s"),
		*GetName(), *UEnum::GetValueAsString(StoredItem));

	// 가구 안의 아이템이 바뀌었으니, 이전 아이템 때문에 확인만 하고 간 플레이어도 다시 확인할 수 있게 함
	SearchedWithoutRewardActors.Empty();

	// 내놓은 아이템이 없었다면(질문 중에 이미 사용했을 때 등) 가구는 비게 됨
	if (StoredItem == EItemType::None)
	{
		bSearched = true;
		OnRep_Searched();
	}
}
void ACISearchFurniture::MulticastPlaySearchSound_Implementation()
{
	// 서버가 수색을 승인한 뒤 각 화면에서 가구 위치의 소리만 재생함
	UCIGameAudio::PlaySearchAtLocation(this, GetActorLocation());
}
