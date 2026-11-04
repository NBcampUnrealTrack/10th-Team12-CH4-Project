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

void ACIGameModeBase::OnChaseTimeOver()
{
    EndMatch(ECIPlayerRole::Police, ECIMatchEndReason::TimeOver); // 시간 종료. 경찰 승
}

void ACIGameModeBase::EndMatch(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason)
{
    ACIGameStateBase* CIGameState = GetCIGameState();
    if (!CIGameState || CIGameState->Phase == ECIMatchPhase::MatchEnd) // 이미 끝났으면 무시
    {
        return;
    }

    GetWorldTimerManager().ClearTimer(PhaseTimerHandle); // 남은 단계 타이머 취소

    CIGameState->SetMatchResult(InWinnerRole, InEndReason); // 결과 기록
    CIGameState->SetPhase(ECIMatchPhase::MatchEnd, 0.0);
}

void ACIGameModeBase::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

#if WITH_EDITOR
    // This test uses the real replicated state without changing packaged match rules.
    if (GetWorld()->WorldType != EWorldType::PIE ||
        CVarCIHUDPreview.GetValueOnGameThread() == 0 ||
        !GetWorld()->GetMapName().EndsWith(TEXT("L_Museum_FinalBase_P01")))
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