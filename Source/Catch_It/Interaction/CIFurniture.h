#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CIInteractable.h"
#include "CIItemTypes.h" 
#include "CIFurniture.generated.h"

// 가구 부모 클래스

UCLASS(Abstract)
class ACIFurniture : public AActor, public ICIInteractable
{
	GENERATED_BODY()

public:
	ACIFurniture();

	// 상호작용할 수 있는 상태인가
	virtual bool CanInteract(AActor* Interactor) const override;

	// 상호작용이 실제로 일어났을 때 할 일
	virtual void Interact(AActor* Interactor) override;

	// 서버 전용. 교체 질문이 끝났을 때 인벤토리가 호출
	virtual void OnItemResolved(AActor* Taker, bool bAccepted, EItemType ReplacedItem);

protected:
	// 가구 외형 / 상호작용 감지용 콜리전
	UPROPERTY(VisibleAnywhere, Category = "Furniture")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

