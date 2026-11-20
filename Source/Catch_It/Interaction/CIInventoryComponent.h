#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CIItemTypes.h"
#include "CITrap.h"
#include "CIInventoryComponent.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCIOnDirectionShown, FVector, TargetLocation, float, Duration);
// 갱신은 시작 이벤트와 분리해서 파동 지속시간이 매번 다시 시작되지 않게 함
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCIOnDetectorLocationUpdated, FVector, TargetLocation, bool, bTracking);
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


// 본인 클라이언트에서 발생함. 발견한 아이템의 F 교체 안내용
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReplaceRequested, EItemType, NewItem, EItemType, OldItem);

// 교체가 끝나거나 취소됐을 때 본인 안내를 숨김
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

	// F키로 교체하거나 가구를 떠났을 때 서버에서 처리함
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

	// 서버의 F 상호작용에서 교체 대기 여부를 확인함
	bool HasPendingReplacement() const { return PendingItem != EItemType::None; }
	// 본인 HUD는 발견한 아이템과 가구만 읽음
	bool IsAwaitingReplacement() const { return bAwaitingReplacement; }
	AActor* GetReplacementSource() const { return LocalReplacementSource.Get(); }
	EItemType GetReplacementItem() const { return LocalReplacementItem; }

	// 본인 클라이언트에서 발생함. 발견한 아이템의 F 교체 안내용
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnReplaceRequested OnReplaceRequested;

	// 교체가 끝나거나 취소됐을 때 본인 안내를 숨김
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnReplaceCancelled OnReplaceCancelled;

	// 슬롯의 아이템이 바뀌면 발생. HUD 아이템 칸 갱신용.
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnInventoryItemChanged OnItemChanged;

	// 열쇠 개수가 바뀌면 발생. HUD 열쇠 표시 갱신용.
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnKeyCountChanged OnKeyCountChanged;

	// 표시 대상 한 곳마다 한 번씩 호출
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FCIOnDirectionShown OnDirectionShown;
	UPROPERTY(BlueprintAssignable, Category="Inventory|UI")
	FCIOnDetectorLocationUpdated OnDetectorLocationUpdated;

	// 복제할 변수 등록
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 출처 없는 테스트 지급의 대기 시간임. 실제 가구는 떠날 때 취소함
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

	// 서버에서 본인 HUD에 발견한 아이템과 가구를 알려줌
	UFUNCTION(Client, Reliable)
	void ClientRequestReplace(EItemType NewItem, EItemType OldItem, AActor* Source);

	// 교체 완료나 취소 후 본인 안내를 지움
	UFUNCTION(Client, Reliable)
	void ClientCancelReplace();

	// 테스트용
	UPROPERTY(EditAnywhere, Category = "Inventory|Debug")
	bool bIgnoreRoleForTest = false;



	// 정면 기준 좌우 허용 각도(테이저)
	UPROPERTY(EditAnywhere, Category = "Inventory|Item", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float TaserHalfAngle = 45.f;

	// 테이저 (임시수치)
	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	float TaserRange = 300.f;               // 사거리

	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	float TaserSlowMultiplier = 0.5f;     // 이동 속도 배율

	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	float TaserSlowDuration = 3.f;        // 감속 지속 시간

	// true: 벽이나 가구에 가려진 대상은 맞지 않음
	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	bool bTaserRequiresLineOfSight = false;

	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	TEnumAsByte<ECollisionChannel> TaserFindChannel = ECC_Pawn;

	// 탐지기 (임시 수치)
	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	float DetectorDisplayDuration = 2.f;          // 방향 표시 유지 시간

	// 디버그 선으로 방향 표시. UI/이펙트로 교체하면 끔
	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	bool bDrawDebugDirections = true;

	// 도둑들의 위치를 보내 방향 표시 요청
	UFUNCTION(Client, Reliable)
	void ClientShowDirections(const TArray<FVector>& TargetLocations, float Duration);

	// 덫 아이템 설정
	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Item")
	TSubclassOf<ACITrap> TrapClass;

private:
	// 가구에서 멀어지거나 가구가 없어지면 서버에서도 대기를 취소함
	void CheckReplacementRange();
	bool IsReplacementSourceInRange() const;
	FTimerHandle ReplacementRangeTimer;
	bool bReplacementHasSource = false;
	bool bAwaitingReplacement = false;
	TWeakObjectPtr<AActor> LocalReplacementSource;
	EItemType LocalReplacementItem = EItemType::None;

	// 슬롯 값을 바꾸고 이벤트까지 한 번에 처리하는 내부 도우미 (서버에서 사용)
	void SetCurrentItem(EItemType NewItem);

	// 이 역할이 해당 아이템을 가질 수 있는가
	bool IsItemAllowedForOwner(EItemType Item) const;

	// 사용한 아이템의 효과를 적용
	void ApplyItemEffect(EItemType Item, const FVector& AimDir);

	// 지금 아이템을 사용할 수 있는가. 추격 중일 때만 사용하기 위함
	bool CanUseItemNow() const;

	// 테이저 사용
	void UseTaser();

	// 이 폰이 도둑인가
	bool IsThiefTarget(const APawn* Pawn) const;

	// 추격 중에만 열쇠를 획득할 수 있게
	bool IsKeyCollectionAllowed() const;

	// 서버 전용. 탐지기 사용
    void UseDetector();
    // 처음 고른 도둑만 기존 지속시간 동안 서버에서 0.1초마다 확인함
    void UpdateDetectorTracking();
    void StopDetectorTracking();
    TWeakObjectPtr<APawn> DetectorTrackedPawn;
    FTimerHandle DetectorTrackingTimer;
    double DetectorTrackingEndsAt = 0.0;
    UFUNCTION(Client, Reliable)
    void ClientUpdateDetectorLocation(FVector_NetQuantize TargetLocation, bool bTracking);

	// 덫 설치
	void UseTrap();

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

	// 에너지 드링크 효과 (임시 수치)
	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	float EnergyDrinkSpeedMultiplier = 1.25f;

	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	float EnergyDrinkDuration = 5.f;




};
