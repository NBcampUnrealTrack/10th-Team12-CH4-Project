#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "CIStatusEffectComponent.generated.h"


// 일시적인 상태 효과(이동 속도 증가/감소)를 관리하는 컴포넌트

UCLASS(ClassGroup = (Interaction), meta = (BlueprintSpawnableComponent))
class UCIStatusEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCIStatusEffectComponent();

	// Duration초 동안 이동 속도를 Multiplier배로 (에너지 드링크: 1보다 큰 값)
	void ApplySpeedBoost(float Multiplier, float Duration);

	// Duration초 동안 이동 속도를 Multiplier배로 (테이저: 1보다 작은 값, 덫: 0이면 이동 불가)
	void ApplySpeedSlow(float Multiplier, float Duration);

	// 테이저 쏜 사람도 정지
	void ApplyTaserSelfStop(float Duration);
	void EndTaserSelfStop();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 증가와 감소를 곱한 최종 이동 속도 배율
	UPROPERTY(ReplicatedUsing = OnRep_SpeedMultiplier)
	float SpeedMultiplier = 1.f;

	UFUNCTION()
	void OnRep_SpeedMultiplier();


private:
	// 증가/감소 배율을 곱해 최종 배율을 갱신하고 서버의 이동 속도에 반영
	void RefreshSpeed();

	// 최종 배율을 캐릭터 이동 속도에 반영
	void ApplySpeedToMovement();

	// 시간이 끝났을 때 호출
	void EndBoost();
	void EndSlow();

	// 서버 전용 각 효과의 현재 배율
	float BoostMultiplier = 1.f;
	float SlowMultiplier = 1.f;

	FTimerHandle BoostTimer;
	FTimerHandle SlowTimer;

	// 효과가 없을 때의 기본 속도. BeginPlay에서 이동 컴포넌트 값을 기록
	float BaseUnassignedSpeed = 0.f;
	float BasePoliceSpeed = 0.f;
	float BaseThiefSpeed = 0.f;



	FTimerHandle TaserSelfStopTimer;

	float TaserSelfStopMultiplier = 1.f;

};