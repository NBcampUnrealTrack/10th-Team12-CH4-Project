#include "GameMode/CILobbyGameMode.h"
#include "Controller/CILobbyPlayerController.h"
#include "State/CIPlayerState.h"
#include "State/CIGameStateBase.h"

ACILobbyGameMode::ACILobbyGameMode()
{
    PlayerControllerClass = ACILobbyPlayerController::StaticClass();
    PlayerStateClass = ACIPlayerState::StaticClass();
    GameStateClass = ACIGameStateBase::StaticClass();

    DefaultPawnClass = nullptr;
    // Keep the empty base HUD; this lobby has no match HUD.
    bUseSeamlessTravel = true;
}