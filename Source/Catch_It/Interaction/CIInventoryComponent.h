#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CIItemTypes.h"
#include "CIInventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIOnAlreadyHaveItem, EItemType, Item);

// 아이템 획득 시도의 결과
UENUM(BlueprintType)
// 이미 같은 아이템을 가지고 있어 획득하지 못했을 때 알림
enum class EAcquireResult : uint8
{
	Equipped,         // 자동장착(슬롯 비어있을때)
	KeyAdded,         // 열쇠 개수(슬롯과 관계 X)
	AwaitingReplace,  // 교체여부
	Rejected,         // 잘못된 요청
	WrongRole,        // 역할에 따라 가질 수 없는 아이템
	AlreadyHave   // 이미 같은 아이템을 들고 있음
};

// 본인 클라이언트에서 발생. 교체 질문 팝업을 띄움
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReplaceRequested, EItemType, NewItem, EItemType, OldItem);

// 본인 클라이언트에서 발생. 시간 초과로 질문이 취소됨. 팝업을 닫음
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnReplaceCancelled);

// 슬롯의 아이템이 바뀌었을 때 발생. HUD의 아이템 칸 갱신용. 서버와 본인 클라이언트에서 발생
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInventoryItemChanged, EItemType, NewItem);

// 열쇠 개수가 바뀌었을 때 발생. HUD의 열쇠 표시 갱신용. 서버와 본인 클라이언트에서 발생
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKeyCountChanged, int32, NewKeyCount);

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

	// 본인 클라이언트에서 발생. 교체 질문 팝업을 띄움
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnReplaceRequested OnReplaceRequested;

	// 본인 클라이언트에서 발생. 시간 초과로 질문이 취소됨. 팝업을 닫음
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnReplaceCancelled OnReplaceCancelled;

	// 슬롯의 아이템이 바뀌면 발생. HUD 아이템 칸 갱신용.
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnInventoryItemChanged OnItemChanged;

	// 열쇠 개수가 바뀌면 발생. HUD 열쇠 표시 갱신용.
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnKeyCountChanged OnKeyCountChanged;

	// 복제할 변수 등록
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 교체 질문에 답이 없을 때 자동 거절까지 기다리는 시간(초). 0 이하면 시간 제한 없음.
	UPROPERTY(EditAnywhere, Category = "Inventory")
	float ReplaceTimeout = 10.f;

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

	// 서버 -> 본인 클라이언트: 교체 질문을 UI에 띄우라고 알림
	UFUNCTION(Client, Reliable)
	void ClientRequestReplace(EItemType NewItem, EItemType OldItem);

	// 서버 -> 본인 클라이언트: 질문이 취소됐으니 팝업을 닫으라고 알림
	UFUNCTION(Client, Reliable)
	void ClientCancelReplace();

	// 테스트용
	UPROPERTY(EditAnywhere, Category = "Inventory|Debug")
	bool bIgnoreRoleForTest = false;

private:
	// 슬롯 값을 바꾸고 이벤트까지 한 번에 처리하는 내부 도우미 (서버에서 사용)
	void SetCurrentItem(EItemType NewItem);

	// 이 역할이 해당 아이템을 가질 수 있는가
	bool IsItemAllowedForOwner(EItemType Item) const;

public:
	// 이미 가지고 있는 아이템을 더 획득하지 못 할 때 호출
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FCIOnAlreadyHaveItem OnAlreadyHave;

	// 시간 초과 시 자동 거절 (서버)
	void OnReplaceTimeout();

	// 교체 질문 시간 제한 타이머
	FTimerHandle ReplaceTimer;

protected:
	// 서버 -> 이 컴포넌트 주인 클라이언트에게만 알림
	UFUNCTION(Client, Reliable)
	void ClientNotifyAlreadyHave(EItemType Item);
};