#pragma once

#include "CoreMinimal.h"
#include "CIFurniture.h"
#include "CIItemTypes.h"
#include "CISearchFurniture.generated.h"

// 수색 가구

UCLASS()
class ACISearchFurniture : public ACIFurniture
{
	GENERATED_BODY()

public:
	// 완료 안내에서 읽기만 함. 수색 판정은 기존 서버 코드가 맡음
	bool IsSearched() const { return bSearched; }
	// 역할이 달라 못 가져간 가구도 본인이 확인한 적 있는지 서버에서 확인함
	bool WasSearchedBy(AActor* Interactor) const;

	virtual bool CanInteract(AActor* Interactor) const override;
	virtual void Interact(AActor* Interactor) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnItemResolved(AActor* Taker, bool bAccepted, EItemType ReplacedItem) override;

protected:
	// 임시 | 수색하면 나올 아이템 / 랜덤 뽑기 로직에 연결
	UPROPERTY(EditAnywhere, Category = "Furniture")
	EItemType ItemToGive = EItemType::Taser;

	// 이번 수색에서 나올 아이템을 정한다. (지금은 고정값. 나중에 랜덤 뽑기 함수로 교체)
	EItemType DecideItem() const;

	// 이미 수색했는지에 대한 여부
	UPROPERTY(ReplicatedUsing = OnRep_Searched)
	bool bSearched = false;

	// 지금 이 가구 안에 들어 있는 아이템. 교체하면 플레이어 인벤에 있던 아이템이 들어감
	EItemType StoredItem = EItemType::None;
	
	// 서버 | 가구 안의 아이템을 정했는지
	bool bContentDecided = false;

	// 교체 질문에 답하는 동안 다른 플레이어는 이 가구를 못 엶
	UPROPERTY(Replicated)
	TWeakObjectPtr<AActor> ReplacingActor;

	// 보상은 남겨두고 확인한 캐릭터만 기억함. 본인 HUD도 같은 상태를 읽게 복제함
	UPROPERTY(Replicated)
	TArray<TObjectPtr<AActor>> SearchedWithoutRewardActors;

	// 같은 캐릭터가 교체를 취소하고 다시 눌러도 서랍 소리가 반복되지 않게 함
	TSet<TWeakObjectPtr<AActor>> SearchSoundPlayedFor;

	// 실제 수색은 서버에서 결정하고, 주변에 들리는 소리만 각 화면에서 재생함
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlaySearchSound();

	UFUNCTION()
	void OnRep_Searched();
};
