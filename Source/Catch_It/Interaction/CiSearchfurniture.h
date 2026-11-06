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
	virtual bool CanInteract(AActor* Interactor) const override;
	virtual void Interact(AActor* Interactor) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnItemResolved(AActor* Taker, bool bAccepted) override;

protected:
	// 임시 | 수색하면 나올 아이템 / 랜덤 뽑기 로직에 연결
	UPROPERTY(EditAnywhere, Category = "Furniture")
	EItemType ItemToGive = EItemType::Taser;

	// 이번 수색에서 나올 아이템을 정한다. (지금은 고정값. 나중에 랜덤 뽑기 함수로 교체)
	EItemType DecideItem() const;

	// 이미 수색했는지에 대한 여부
	UPROPERTY(ReplicatedUsing = OnRep_Searched)
	bool bSearched = false;

	// 교체 질문에 답하는 동안 다른 플레이어는 이 가구를 못 엶
	TWeakObjectPtr<AActor> ReplacingActor;

	UFUNCTION()
	void OnRep_Searched();
};
