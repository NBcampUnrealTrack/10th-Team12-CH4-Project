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

void ACIGameStateBase::InitializeMatchEntry(const TArray<int32>& PlayerIds)
{
	// 서버에서 기능을 수행.
	if (!HasAuthority())
	{
		return;
	}

	// 예상 접속 플레이어 초기화.
    ExpectedMatchPlayerIds.Empty();
	// 접속 완료 플레이어 초기화.
    EnteredMatchPlayerIds.Empty();

    for (int32 PlayerId : PlayerIds)
    {
		// 예상 접속 플레이어 추가.
        ExpectedMatchPlayerIds.Add(PlayerId);
    }
}

bool ACIGameStateBase::IsExpectedMatchPlayer(int32 PlayerId) const
{
	// 인자 값 PlayerId가 목록에 있는지 확인.
    return ExpectedMatchPlayerIds.Contains(PlayerId);
}

bool ACIGameStateBase::HasPlayerEnteredMatch(int32 PlayerId) const
{
	// 인자 값 PlayerId가 목록에 있는지 확인.
    return EnteredMatchPlayerIds.Contains(PlayerId);
}

bool ACIGameStateBase::MarkPlayerEnteredMatch(int32 PlayerId)
{
	// 서버가 아닐 경우, 접속 목록에 없는 플레이어 일 경우, 이미 접속한 플레이어 일 경우를 확인.
    if (!HasAuthority() || !IsExpectedMatchPlayer(PlayerId) || HasPlayerEnteredMatch(PlayerId))
    {
        return false;
    }

	// 접속 완료 플레이어 목록에 추가.
    EnteredMatchPlayerIds.Add(PlayerId);
    return true;
}

void ACIGameStateBase::RemoveMatchParticipant(int32 PlayerId)
{
	if (!HasAuthority())
	{
		return;
	}

	// 예상 접속 플레이어 목록에서 제거.
    ExpectedMatchPlayerIds.Remove(PlayerId);
	// 접속 완료 플레이어 목록에서 제거.
    EnteredMatchPlayerIds.Remove(PlayerId);
}

bool ACIGameStateBase::HaveAllPlayersEnteredMatch() const
{
	// 예상 접속 플레이어 수와 접속 완료 플레이어 수를 확인.
    return ExpectedMatchPlayerIds.Num() > 0 &&
        EnteredMatchPlayerIds.Num() == ExpectedMatchPlayerIds.Num();
}
