#include "State/CIGameStateBase.h"
#include "Net/UnrealNetwork.h"

void ACIGameStateBase::SetPhase(ECIMatchPhase NewPhase, double Duration)
{
	if (!HasAuthority()) // 서버가 아닐경우 리턴 
	{
		return;
	}

	Phase = NewPhase; // 현재 단계를 새 값으로 바꿈
	PhaseEndServerTime = GetServerWorldTimeSeconds() + Duration; // 끝나는 시각 = 현재시각 + 단계 지속 시간

	OnRep_Phase(); // 직접 호출.
}

void ACIGameStateBase::SetMatchResult(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason)
{
	if (!HasAuthority()) // 서버가 아닐 경우 리턴
	{
		return;
	}

	WinnerRole = InWinnerRole; // 이긴 역할
	EndReason = InEndReason; // 끝난 이유
}

double ACIGameStateBase::GetRemainingTime() const
{
	return FMath::Max(0.0, PhaseEndServerTime - GetServerWorldTimeSeconds()); // 남은 시간 = 끝나는 시각 - 현재 시각
}

void ACIGameStateBase::OnRep_Phase() // 단계 바뀌면 델리게이트
{
	OnPhaseChanged.Broadcast(Phase);
}

void ACIGameStateBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const // 이 클래스에서 복제할 변수 목록
{
	//부모 클래스 복제
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 만든 변수 복제
	DOREPLIFETIME(ACIGameStateBase, Phase);
	DOREPLIFETIME(ACIGameStateBase, PhaseEndServerTime);
	DOREPLIFETIME(ACIGameStateBase, WinnerRole);
	DOREPLIFETIME(ACIGameStateBase, EndReason);
}