#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CIInteractable.h"
#include "TimerManager.h"
#include "CIEscapeDoor.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEscapeInteracted, AActor*, Escaper);
// 탈출구
UCLASS()
class ACIEscapeDoor : public AActor, public ICIInteractable
{
	GENERATED_BODY()

public:
	ACIEscapeDoor();

	virtual bool CanInteract(AActor* Interactor) const override;
	virtual void Interact(AActor* Interactor) override;

	// Escaper: 탈출구를 이용한 캐릭터
	UPROPERTY(BlueprintAssignable, Category = "Escape")
	FOnEscapeInteracted OnEscapeInteracted;

	// 서버에서 탈출구 상호작용을 취소한다.
	void CancelEscapeHold(AActor* Interactor);

    // 안내 문구에도 실제 설정된 유지 시간을 사용함
    float GetEscapeHoldDuration() const { return EscapeHoldDuration; }

protected:
	// 상호작용 감지용 콜리전
	UPROPERTY(VisibleAnywhere, Category = "Escape")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// 테스트용 | true면 역할을 무시
	UPROPERTY(EditAnywhere, Category = "Escape|Debug")
	bool bIgnoreRoleForTest = false;

	// 탈출구 상호작용에 필요한 시간 (초)
	UPROPERTY(EditDefaultsOnly, Category = "Escape|Hold",
		meta = (ClampMin = "0.1"))
	float EscapeHoldDuration = 5.0f;

	// 현재 상호작용 중인 플레이어
	TWeakObjectPtr<AActor> HoldingInteractor;

	// 서버에서 상호작용 시작 시간을 기록한다.
	float EscapeHoldStartTime = 0.0f;

	// 진행 상태를 주기적으로 확인하는 타이머
	FTimerHandle EscapeHoldTimer;

	// 탈출 진행 중 조건을 주기적으로 검사한다.
	void CheckEscapeHold();

	// 탈출 가능 상태가 계속 유지되고 있는지 검사한다.
	bool IsEscapeHoldValid(AActor* Interactor) const;

	// 이미 탈출이 처리됐는지
	bool bUsed = false;


};