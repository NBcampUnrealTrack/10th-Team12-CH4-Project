#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CIItemTypes.h"
#include "CIInventoryComponent.generated.h"


// 아이템 획득 시도(TryAcquireItem)의 결과
UENUM(BlueprintType)
enum class EAcquireResult : uint8
{
	Equipped,         // 자동장착(슬롯 비어있을때)
	KeyAdded,         // 열쇠 개수(슬롯과 관계 X)
	AwaitingReplace,  // 교체여부
	Rejected,         // 잘못된 요청
	WrongRole         // 역할에 따라 가질 수 없는 아이템
};

UCLASS(ClassGroup = (Interaction), meta = (BlueprintSpawnableComponent))
class UCIInventoryComponent : public UActorComponent
{
	GENERATED_BODY()
	 
public:
	UCIInventoryComponent();

	// 서버 전용. 가구에서 아이템을 발견했을 때 호출
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	EAcquireResult TryAcquireItem(EItemType NewItem, AActor* Source = nullptr);

	// 서버 전용. 열쇠 개수를 늘림
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void AddKey(int32 Amount = 1);

	// 교체 질문에 대한 답을 서버에 보냄. UI의 예/아니오 버튼에서 호출.
	UFUNCTION(BlueprintCallable, Server, Reliable, Category = "Inventory")
	void ServerRespondReplace(bool bAccept);

	//슬롯의 아이템을 사용. OnItemUsed 이벤트를 발생
	UFUNCTION(BlueprintCallable, Server, Reliable, Category = "Inventory")
	void ServerUseItem(FVector_NetQuantizeNormal AimDirection);

	// 디버그 전용: 클라이언트가 스스로 아이템을 받아 테스트할 수 있게 열어둔 테스트 함수.
	UFUNCTION(BlueprintCallable, Server, Reliable, Category = "Inventory|Debug")
	void ServerDebugGiveItem(EItemType Item);

	// 현재 슬롯의 아이템 (없으면 None)
	UFUNCTION(BlueprintPure, Category = "Inventory")
	EItemType GetCurrentItem() const { return CurrentItem; }

	// 슬롯에 아이템이 있는지
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool HasItem() const { return CurrentItem != EItemType::None; }

	// 현재 열쇠 개수
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetKeyCount() const { return KeyCount; }

	// 열쇠를 Required개 이상 가졌는지 (탈출구가 사용)
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool HasKeys(int32 Required) const { return KeyCount >= Required; }

	// 복제할 변수 등록
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	// 현재 슬롯의 아이템. 서버에서 바꾸면 본인 클라이언트에 복제
	UPROPERTY(ReplicatedUsing = OnRep_CurrentItem)
	EItemType CurrentItem = EItemType::None;

	// 열쇠 개수. 서버에서 바꾸면 본인 클라이언트에 복제
	UPROPERTY(ReplicatedUsing = OnRep_KeyCount)
	int32 KeyCount = 0;

	// 서버 전용(복제 X): 플레이어의 교체 답을 기다리고 있는 새 아이템
	EItemType PendingItem = EItemType::None;
	
	TWeakObjectPtr<AActor> PendingSource;

	// CurrentItem 값이 클라이언트에 도착했을 때 호출
	UFUNCTION()
	void OnRep_CurrentItem();

	// KeyCount 값이 클라이언트에 도착했을 때 호출
	UFUNCTION()
	void OnRep_KeyCount();

	// 테스트용
	UPROPERTY(EditAnywhere, Category = "Inventory|Debug")
	bool bIgnoreRoleForTest = false;

private:
	// 슬롯 값을 바꾸고 이벤트까지 한 번에 처리하는 내부 도우미 (서버에서 사용)
	void SetCurrentItem(EItemType NewItem);

	// 이 역할이 해당 아이템을 가질 수 있는가
	bool IsItemAllowedForOwner(EItemType Item) const;
};