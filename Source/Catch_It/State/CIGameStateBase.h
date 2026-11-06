#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameMode/CITypes.h"
#include "CIGameStateBase.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIOnPhaseChanged, ECIMatchPhase, NewPhase); //진행 단계 바뀌면 알리는 델리게이트

UCLASS()
class CATCH_IT_API ACIGameStateBase : public AGameStateBase
{
	GENERATED_BODY()
	
public:
    // 접속 확인을 위한 준비 함수.
    void InitializeMatchEntry(const TArray<int32>& PlayerIds);
	// 예상 접속 플레이어 인지 확인하는 함수.
    bool IsExpectedMatchPlayer(int32 PlayerId) const;
	// 접속 완료 플레이어 인지 확인하는 함수.
    bool HasPlayerEnteredMatch(int32 PlayerId) const;
	// 방금 접속 완료했는지 확인하는 함수.
    bool MarkPlayerEnteredMatch(int32 PlayerId);
	// 게임에서 나간 플레이어를 처리하는 함수.
    void RemoveMatchParticipant(int32 PlayerId);
	// 모든 플레이어 접속 완료를 확인하는 함수.
    bool HaveAllPlayersEnteredMatch() const;

	// 예상 접속 플레이어 목록 Getter 함수.
    int32 GetExpectedMatchPlayerCount() const
	{
		return ExpectedMatchPlayerIds.Num();
	}
	// 접속 완료 플레이어 목록 Getter 함수.
    int32 GetEnteredMatchPlayerCount() const
	{
		return EnteredMatchPlayerIds.Num();
	}

	void SetPhase(ECIMatchPhase NewPhase, double Duration); // 단계 설정 함수

	void SetMatchResult(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason); // 매치 결과 기록

	UFUNCTION(BlueprintPure)
	double GetRemainingTime() const; // 남은 시간

	UPROPERTY(BlueprintAssignable)
	FCIOnPhaseChanged OnPhaseChanged; // 델리게이트용 이벤트 변수

	UPROPERTY(ReplicatedUsing = OnRep_Phase, BlueprintReadOnly)
	ECIMatchPhase Phase = ECIMatchPhase::WaitingForPlayers; // 현재 단계

	UPROPERTY(Replicated, BlueprintReadOnly)
	ECIPlayerRole WinnerRole = ECIPlayerRole::None; // 이긴 역할. playerstate의 playerrole이 gamestate의 winnerrole과 같으면 승리

	UPROPERTY(Replicated, BlueprintReadOnly)
	ECIMatchEndReason EndReason = ECIMatchEndReason::None; // 끝난 이유

protected:
	UPROPERTY(Replicated)
	double PhaseEndServerTime = 0.0; // 현재 단계가 끝나는 시간

	UFUNCTION()
	void OnRep_Phase(); // 단계 바뀌었을때 호출

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override; // 어떤 변수를 복제할지 정하는 함수
private:
	// 예상 접속 플레이어 목록.
    TSet<int32> ExpectedMatchPlayerIds;
	// 접속 완료 플레이어 목록.
    TSet<int32> EnteredMatchPlayerIds;
};
