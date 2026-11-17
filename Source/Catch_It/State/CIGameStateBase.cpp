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

void ACIGameStateBase::AddCollectedKey()
{
	if (!HasAuthority()) // 서버가 아닐 경우 리턴
	{
		return;
	}

	CollectedKeys = FMath::Min(CollectedKeys + 1, RequiredKeys); // 1개 추가 (필요 개수를 넘지 않게)
	OnRep_KeyCount(); // 서버에서는 OnRep이 자동 호출되지 않으므로 직접 호출
}

bool ACIGameStateBase::HasEnoughKeys() const
{
	return CollectedKeys >= RequiredKeys; // 모은 수가 필요한 수 이상이면 true
}

void ACIGameStateBase::InitThiefStates(const TArray<APlayerState*>& Thieves)
{
	if (!HasAuthority()) // 서버가 아닐 경우 리턴
	{
		return;
	}

	ThiefStates.Reset(); // 기존 목록 비우기

	for (APlayerState* Thief : Thieves)
	{
		if (Thief)
		{
			FCIThiefState NewState;
			NewState.PlayerState = Thief;
			NewState.Status = ECIThiefStatus::Active; // 처음엔 전원 활동 중
			ThiefStates.Add(NewState);
		}
	}

	OnRep_ThiefStates(); // 서버에서는 OnRep이 자동 호출되지 않으므로 직접 호출
}

bool ACIGameStateBase::SetThiefStatus(APlayerState* Thief, ECIThiefStatus NewStatus)
{
	if (!HasAuthority() || !Thief) // 서버가 아니거나 대상이 없으면 실패
	{
		return false;
	}

	for (FCIThiefState& State : ThiefStates)
	{
		if (State.PlayerState == Thief) // 해당 도둑을 찾으면
		{
			if (State.Status != ECIThiefStatus::Active) // 이미 체포됐거나 탈출했으면 변경 불가
			{
				return false;
			}

			State.Status = NewStatus;
			OnRep_ThiefStates();
			return true;
		}
	}

	return false; // 목록에 없는 도둑
}

void ACIGameStateBase::RemoveThief(APlayerState* Thief)
{
	if (!HasAuthority() || !Thief)
	{
		return;
	}

	// 해당 도둑과 같은 항목을 전부 제거하고, 제거한 개수를 받음
	const int32 RemovedCount = ThiefStates.RemoveAll([Thief](const FCIThiefState& State)
		{
			return State.PlayerState == Thief;
		});

	if (RemovedCount > 0) // 실제로 지웠을 때만 알림
	{
		OnRep_ThiefStates();
	}
}

int32 ACIGameStateBase::GetThiefCountByStatus(ECIThiefStatus Status) const // 해당 상태인 도둑 수
{
	int32 Count = 0;

	for (const FCIThiefState& State : ThiefStates)
	{
		if (State.Status == Status)
		{
			++Count;
		}
	}

	return Count;
}

double ACIGameStateBase::GetRemainingTime() const
{
	return FMath::Max(0.0, PhaseEndServerTime - GetServerWorldTimeSeconds()); // 남은 시간 = 끝나는 시각 - 현재 시각
}

void ACIGameStateBase::OnRep_Phase() // 단계 바뀌면 델리게이트
{
	OnPhaseChanged.Broadcast(Phase);
}

void ACIGameStateBase::OnRep_KeyCount()
{
	// [디버그] 서버와 클라이언트가 가진 팀 열쇠 개수를 확인한다.
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[TeamKeys][%s] CollectedKeys=%d / RequiredKeys=%d"),
		HasAuthority() ? TEXT("Server") : TEXT("Client"),
		CollectedKeys,
		RequiredKeys
	);

	OnKeyCountChanged.Broadcast(CollectedKeys, RequiredKeys); // 모은 수와 필요한 수를 함께 알림
}

void ACIGameStateBase::OnRep_ThiefStates()
{
	OnThiefStatesChanged.Broadcast(); // 도둑 목록이 바뀌었다고 알림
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
	DOREPLIFETIME(ACIGameStateBase, CollectedKeys);
	DOREPLIFETIME(ACIGameStateBase, RequiredKeys);
	DOREPLIFETIME(ACIGameStateBase, ThiefStates);
}