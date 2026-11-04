#include "GameMode/CILobbyGameMode.h"
#include "Controller/CILobbyPlayerController.h"
#include "State/CIPlayerState.h"
#include "State/CIGameStateBase.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

ACILobbyGameMode::ACILobbyGameMode()
{
    PlayerControllerClass = ACILobbyPlayerController::StaticClass();
    PlayerStateClass = ACIPlayerState::StaticClass();
    GameStateClass = ACIGameStateBase::StaticClass();

    DefaultPawnClass = nullptr;
    // Keep the empty base HUD; this lobby has no match HUD.
    bUseSeamlessTravel = true;
}

void ACILobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    if (ACIPlayerState* PS = NewPlayer->GetPlayerState<ACIPlayerState>())
    {
        // The existing ServerSelectRole RPC also broadcasts this event on the server.
        PS->OnPreferredRoleChanged.AddUniqueDynamic(
            this, &ThisClass::HandlePreferredRoleChanged);
    }

    UpdateTravelCountdown();
}

void ACILobbyGameMode::Logout(AController* Exiting)
{
    ACIPlayerState* ExitingState = Exiting->GetPlayerState<ACIPlayerState>();
    if (ExitingState)
    {
        ExitingState->OnPreferredRoleChanged.RemoveDynamic(
            this, &ThisClass::HandlePreferredRoleChanged);
    }

    Super::Logout(Exiting);
    // PlayerArray may still contain the departing PlayerState during Logout.
    UpdateTravelCountdown(ExitingState);
}

void ACILobbyGameMode::HandlePreferredRoleChanged(ECIPlayerRole NewRole)
{
    UpdateTravelCountdown();
}

bool ACILobbyGameMode::HaveAllPlayersSelectedRole(const APlayerState* ExcludedPlayer) const
{
    if (!GameState) return false;

    int32 PlayerCount = 0;
    for (APlayerState* PS : GameState->PlayerArray)
    {
        if (!IsValid(PS) || PS == ExcludedPlayer || PS->IsInactive()) continue;

        ++PlayerCount;
        const ACIPlayerState* LobbyPlayer = Cast<ACIPlayerState>(PS);
        if (!LobbyPlayer ||
            (LobbyPlayer->PreferredRole != ECIPlayerRole::Police &&
             LobbyPlayer->PreferredRole != ECIPlayerRole::Thief))
        {
            return false;
        }
    }

    // An empty server must remain in the lobby.
    return PlayerCount > 0;
}

void ACILobbyGameMode::UpdateTravelCountdown(const APlayerState* ExcludedPlayer)
{
    if (bTravelRequested) return;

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
