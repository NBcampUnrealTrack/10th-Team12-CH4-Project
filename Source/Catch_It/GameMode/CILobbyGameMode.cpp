// CILobbyGameMode.cpp


#include "GameMode/CILobbyGameMode.h"
#include "Controller/CILobbyPlayerController.h"
#include "State/CIPlayerState.h"
#include "State/CIGameStateBase.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

ACILobbyGameMode::ACILobbyGameMode()
{
	// 로비 게임 모드에서 사용할 플레이어 컨트롤러, 플레이어 상태, 게임 상태 클래스를 설정.
    PlayerControllerClass = ACILobbyPlayerController::StaticClass();
    PlayerStateClass = ACIPlayerState::StaticClass();
    GameStateClass = ACIGameStateBase::StaticClass();

	// 로비 게임 모드에서는 기본 폰을 사용하지 않는다.
    DefaultPawnClass = nullptr;
	// 로비 게임 모드에서는 Seamless Travel을 사용하도록 설정.
    bUseSeamlessTravel = true;
}

void ACILobbyGameMode::PreLogin(const FString& Options, const FString& Address,
    const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);

    // 기존 접속 오류는 유지하고, 관전자도 로비 인원에 포함한다.
    if (ErrorMessage.IsEmpty() && GetNumPlayers() + GetNumSpectators() >= MaxLobbyPlayers)
    {
        ErrorMessage = TEXT("LobbyFull");
        UE_LOG(LogTemp, Display, TEXT("[Lobby] Connection rejected: lobby is full (%d players)."), MaxLobbyPlayers);
    }
}

APlayerController* ACILobbyGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole,
    const FString& Portal, const FString& Options,
    const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    // PreLogin 이후 다른 플레이어가 먼저 입장했을 수 있으므로 다시 검사한다.
    if (GetNumPlayers() + GetNumSpectators() >= MaxLobbyPlayers)
    {
        ErrorMessage = TEXT("LobbyFull");
        UE_LOG(LogTemp, Display, TEXT("[Lobby] Login rejected: lobby is full (%d players)."), MaxLobbyPlayers);
        return nullptr;
    }

    return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
}

void ACILobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    if (ACIPlayerState* PlayerState = NewPlayer->GetPlayerState<ACIPlayerState>())
    {
        // 델리게이트를 사용해 플레이어의 역할을 매개변수로 전달 받는다.
		// 플레이어의 역할이 변경되었을 때 HandlePreferredRoleChanged 함수를 호출하도록 이벤트를 바인딩.
        PlayerState->OnPreferredRoleChanged.AddUniqueDynamic(
            this, &ThisClass::HandlePreferredRoleChanged);
    }

	// 로비의 모든 플레이어가 역할을 선택했는지 확인하고, 서버 이동 타이머를 업데이트.
    UpdateTravelCountdown();
}

void ACILobbyGameMode::Logout(AController* Exiting)
{
	// 로비에서 나가는 플레이어의 PlayerState를 가져온다.
    ACIPlayerState* ExitingState = Exiting->GetPlayerState<ACIPlayerState>();
    if (ExitingState)
    {
		// 로비에서 나가는 플레이어의 이벤트 바인딩을 해제.
        ExitingState->OnPreferredRoleChanged.RemoveDynamic(
            this, &ThisClass::HandlePreferredRoleChanged);
    }

    Super::Logout(Exiting);

	// 로비에서 플레이어가 나갔을 때, 로비의 모든 플레이어가 역할을 선택했는지 확인하고, 서버 이동 타이머를 업데이트.
    UpdateTravelCountdown(ExitingState);
}

void ACILobbyGameMode::HandlePreferredRoleChanged(ECIPlayerRole NewRole)
{
	// 플레이어의 역할이 변경되었을 때, 로비의 모든 플레이어가 역할을 선택했는지 확인하고, 서버 이동 타이머를 업데이트.
    UpdateTravelCountdown();
}

bool ACILobbyGameMode::HaveAllPlayersSelectedRole(const APlayerState* ExcludedPlayer) const
{
	// GameState가 없을 경우, 동작하지 않도록 false를 반환.
    if (!GameState)
    {
        return false;
    }

    int32 PlayerCount = 0;
    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        if (!IsValid(PlayerState) || PlayerState == ExcludedPlayer || PlayerState->IsInactive())
        {
            continue;
        }

        ++PlayerCount;
        const ACIPlayerState* LobbyPlayer = Cast<ACIPlayerState>(PlayerState);
        if (!LobbyPlayer ||
            (LobbyPlayer->PreferredRole != ECIPlayerRole::Police &&
             LobbyPlayer->PreferredRole != ECIPlayerRole::Thief))
        {
            return false;
        }
    }

	// 로비에 플레이어가 2명 이상 존재하는 경우에만 true를 반환.
    return PlayerCount > 1;
}

void ACILobbyGameMode::UpdateTravelCountdown(const APlayerState* ExcludedPlayer)
{
	// 서버 이동이 이미 요청된 경우, 더 이상 진행하지 않는다.
    if (bTravelRequested)
    {
        return;
    }

    FTimerManager& Timers = GetWorldTimerManager();
    if (!HaveAllPlayersSelectedRole(ExcludedPlayer))
    {
        Timers.ClearTimer(TravelTimer);
        if (ACIGameStateBase* LobbyState = GetGameState<ACIGameStateBase>())
        {
            if (LobbyState->Phase == ECIMatchPhase::Countdown)
            {
                LobbyState->SetPhase(ECIMatchPhase::WaitingForPlayers, 0.0);
                LobbyState->ForceNetUpdate();
            }
        }
        return;
    }

    // Re-selecting a role must not restart an already running countdown.
    if (!Timers.IsTimerActive(TravelTimer))
    {
        // Replicate the same server deadline used by the travel timer.
        if (ACIGameStateBase* LobbyState = GetGameState<ACIGameStateBase>())
        {
            LobbyState->SetPhase(ECIMatchPhase::Countdown, 10.0);
            LobbyState->ForceNetUpdate();
        }
        Timers.SetTimer(TravelTimer, this, &ThisClass::TravelToMuseum, 10.f, false);
        UE_LOG(LogTemp, Display, TEXT("[Lobby] All players selected a role. Server travel in 10 seconds."));
    }
}

void ACILobbyGameMode::TravelToMuseum()
{
    if (bTravelRequested || !HaveAllPlayersSelectedRole()) return;

    bTravelRequested = true;
    UE_LOG(LogTemp, Display, TEXT("[Lobby] Traveling to /Game/Maps/L_CatchIt_HideAndChase_P01"));
    if (!GetWorld()->ServerTravel(TEXT("/Game/Maps/L_CatchIt_HideAndChase_P01")))
    {
        bTravelRequested = false;
        if (ACIGameStateBase* LobbyState = GetGameState<ACIGameStateBase>())
        {
            LobbyState->SetPhase(ECIMatchPhase::WaitingForPlayers, 0.0);
            LobbyState->ForceNetUpdate();
        }
        UE_LOG(LogTemp, Error, TEXT("[Lobby] Museum server travel could not be started."));
    }
}

void ACILobbyGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(TravelTimer);
    Super::EndPlay(EndPlayReason);
}
