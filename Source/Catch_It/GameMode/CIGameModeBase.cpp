#include "GameMode/CIGameModeBase.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "UI/CIMatchHUD.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

#if WITH_EDITOR
static TAutoConsoleVariable<int32> CVarCIHUDPreview(
	TEXT("ci.HUDPreview"), 0, TEXT("Enable temporary roles and a countdown in the museum PIE session."));
#endif


ACIGameModeBase::ACIGameModeBase()
{
	//GameModeBase의 멤버 변수들 설정. 이것들을 통해 gamemode가 시작될 때 gamestate 스폰, 플레이어가 접속할 때마다 playerstate 스폰.
	//StaticClass() : 클래스의 정보를 담은 객체 반환.
	GameStateClass = ACIGameStateBase::StaticClass(); 
	PlayerStateClass = ACIPlayerState::StaticClass();
	HUDClass = ACIMatchHUD::StaticClass();
}

ACIGameStateBase* ACIGameModeBase::GetCIGameState() const
{
	return GetGameState<ACIGameStateBase>(); // CIGameState로 캐스팅해서 반환. 실패 시 nullptr
}

void ACIGameModeBase::StartMatch()
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::WaitingForPlayers) // 이미 시작했으면 리턴
	{
		return;
	}

	StartHiding(); // 숨는 시간 시작
}

void ACIGameModeBase::StartHiding()
{
	ACIGameStateBase* CIGameState = GetCIGameState(); // 게임 스테이트 가져오기
	if (!CIGameState) // 안돼있으면 리턴
	{
		return;
	}

	CIGameState->SetPhase(ECIMatchPhase::Hiding, HidingDuration); // 숨는 시간 시작

	GetWorldTimerManager().SetTimer(PhaseTimerHandle, this, &ACIGameModeBase::StartChasing, static_cast<float>(HidingDuration), false);  // 숨는 시간이 끝나면 StartChasing 호출
}

void ACIGameModeBase::StartChasing()
{
	ACIGameStateBase* CIGameState = GetCIGameState(); // 게임 스테이트 가져오기
	if (!CIGameState) // 안돼있으면 리턴
	{
		return;
	}

	CIGameState->SetPhase(ECIMatchPhase::Chasing, ChasingDuration); // 추격 시작

	GetWorldTimerManager().SetTimer(PhaseTimerHandle, this, &ACIGameModeBase::OnChaseTimeOver, static_cast<float>(ChasingDuration), false); // 추격 시간이 끝나면 OnChaseTimeOver 호출
}

void ACIGameModeBase::ReportArrest()
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Chasing) // 추격 중이 아니면 리턴
	{
		return;
	}

	EndMatch(ECIPlayerRole::Police, ECIMatchEndReason::Arrested); // 경찰 승
}

void ACIGameModeBase::ReportEscape()
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Chasing) // 추격 중이 아니면 리턴
	{
		return;
	}

	EndMatch(ECIPlayerRole::Thief, ECIMatchEndReason::Escaped); // 도둑 승
}

void ACIGameModeBase::ReportForfeit(APlayerController* Player)
{
	const ACIGameStateBase* State = GetCIGameState();
	const ACIPlayerState* PlayerState = Player ? Player->GetPlayerState<ACIPlayerState>() : nullptr;
	if (!State || !PlayerState || (State->Phase != ECIMatchPhase::Hiding && State->Phase != ECIMatchPhase::Chasing))
	{
		return;
	}

	// 요청한 쪽의 반대 역할을 승자로 기록함
	const ECIPlayerRole ForfeitingRole = PlayerState->PlayerRole;
	if (ForfeitingRole == ECIPlayerRole::Police || ForfeitingRole == ECIPlayerRole::Thief)
	{
		EndMatch(ForfeitingRole == ECIPlayerRole::Police ? ECIPlayerRole::Thief : ECIPlayerRole::Police,
			ECIMatchEndReason::Forfeited);
	}
}

void ACIGameModeBase::OnChaseTimeOver()
{
	EndMatch(ECIPlayerRole::Police, ECIMatchEndReason::TimeOver); // 시간 종료. 경찰 승
}

void ACIGameModeBase::Logout(AController* Exiting)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	const bool bInMatch = CIGameState && (CIGameState->Phase == ECIMatchPhase::Hiding || CIGameState->Phase == ECIMatchPhase::Chasing); // 지금 게임이 진행중인지.

	if (bInMatch && Exiting)
	{
		if (ACIPlayerState* ExitingPlayerState = Exiting->GetPlayerState<ACIPlayerState>())
		{
			ECIPlayerRole WinnerRole = ECIPlayerRole::None;
			// 나간 사람의 반대 역할이 승리
			if (ExitingPlayerState->PlayerRole == ECIPlayerRole::Police)
			{
				WinnerRole = ECIPlayerRole::Thief;
			}
			else if (ExitingPlayerState->PlayerRole == ECIPlayerRole::Thief)
			{
				WinnerRole = ECIPlayerRole::Police;
			}

			if (WinnerRole != ECIPlayerRole::None) // 역할이 정해진 사람이 나갔을 때만 판정
			{
				EndMatch(WinnerRole, ECIMatchEndReason::Disconnected);
			}
		}
	}

	Super::Logout(Exiting); // 엔진의 기본 퇴장 처리
}

void ACIGameModeBase::EndMatch(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase == ECIMatchPhase::MatchEnd) // 이미 끝났으면 리턴
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(PhaseTimerHandle); // 남은 단계 타이머 취소

	CIGameState->SetMatchResult(InWinnerRole, InEndReason); // 결과 기록
	CIGameState->SetPhase(ECIMatchPhase::MatchEnd, 0.0); // 다음 단계로 설정
}

void ACIGameModeBase::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

#if WITH_EDITOR
	// PIE에서 직접 켠 경우에만 HUD 테스트용 역할을 배정함
	if (GetWorld()->WorldType != EWorldType::PIE ||
		CVarCIHUDPreview.GetValueOnGameThread() == 0 ||
		(!GetWorld()->GetMapName().EndsWith(TEXT("L_Museum_FinalBase_P01")) &&
		 !GetWorld()->GetMapName().EndsWith(TEXT("L_CatchIt_HideAndChase_P01"))))
	{
		return;
	}

	ACIGameStateBase* MatchState = GetGameState<ACIGameStateBase>();
	if (!MatchState || MatchState->Phase != ECIMatchPhase::WaitingForPlayers ||
		MatchState->PlayerArray.Num() != 2)
	{
		return;
	}

	ACIPlayerState* Police = Cast<ACIPlayerState>(MatchState->PlayerArray[0]);
	ACIPlayerState* Thief = Cast<ACIPlayerState>(MatchState->PlayerArray[1]);
	if (Police && Thief)
	{
		Police->SetPlayerRole(ECIPlayerRole::Police);
		Thief->SetPlayerRole(ECIPlayerRole::Thief);
		MatchState->SetPhase(ECIMatchPhase::Chasing, 180.0);
	}
#endif
}
