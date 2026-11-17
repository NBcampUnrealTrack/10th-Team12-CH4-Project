#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameMode/CITypes.h"
#include "CIGameStateBase.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIOnPhaseChanged, ECIMatchPhase, NewPhase); //진행 단계 바뀌면 알리는 델리게이트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCIOnKeyCountChanged, int32, NewCollectedKeys, int32, NewRequiredKeys); // 열쇠 수 바뀌면 알리는 델리게이트

UCLASS()
class CATCH_IT_API ACIGameStateBase : public AGameStateBase
{
	GENERATED_BODY()
	
public:
	void SetPhase(ECIMatchPhase NewPhase, double Duration); // 단계 설정 함수

	void SetMatchResult(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason); // 매치 결과 기록

	void AddCollectedKey(); // 열쇠 1개 추가 (서버의 GameMode만 호출)
	
	UFUNCTION(BlueprintPure)
	bool HasEnoughKeys() const; // 탈출에 필요한 열쇠를 다 모았는지

	UFUNCTION(BlueprintPure)
	double GetRemainingTime() const; // 남은 시간

	UPROPERTY(BlueprintAssignable)
	FCIOnPhaseChanged OnPhaseChanged; // 델리게이트용 이벤트 변수

	UPROPERTY(BlueprintAssignable)
	FCIOnKeyCountChanged OnKeyCountChanged; // 열쇠 수 변경 변수

	UPROPERTY(ReplicatedUsing = OnRep_Phase, BlueprintReadOnly)
	ECIMatchPhase Phase = ECIMatchPhase::WaitingForPlayers; // 현재 단계

	UPROPERTY(Replicated, BlueprintReadOnly)
	ECIPlayerRole WinnerRole = ECIPlayerRole::None; // 이긴 역할. playerstate의 playerrole이 gamestate의 winnerrole과 같으면 승리

	UPROPERTY(Replicated, BlueprintReadOnly)
	ECIMatchEndReason EndReason = ECIMatchEndReason::None; // 끝난 이유

	UPROPERTY(ReplicatedUsing = OnRep_KeyCount, BlueprintReadOnly)
	int32 CollectedKeys = 0; // 모은 열쇠 수

	UPROPERTY(ReplicatedUsing = OnRep_KeyCount, BlueprintReadOnly)
	int32 RequiredKeys = 3; // 탈출에 필요한 열쇠 수

protected:
	UPROPERTY(Replicated)
	double PhaseEndServerTime = 0.0; // 현재 단계가 끝나는 시간

	UFUNCTION()
	void OnRep_Phase(); // 단계 바뀌었을때 호출

	UFUNCTION()
	void OnRep_KeyCount(); // 바뀐 열쇠 수가 클라이언트에 도착하면 호출, UI에 알림

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override; // 어떤 변수를 복제할지 정하는 함수
};