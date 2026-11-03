#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode/CITypes.h"
#include "CILobbyGameMode.generated.h"

class APlayerState;

/** Starts server travel ten seconds after every lobby player has selected a role. */
UCLASS()
class CATCH_IT_API ACILobbyGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACILobbyGameMode();
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UFUNCTION()
    void HandlePreferredRoleChanged(ECIPlayerRole NewRole);

    bool HaveAllPlayersSelectedRole(const APlayerState* ExcludedPlayer = nullptr) const;
    void UpdateTravelCountdown(const APlayerState* ExcludedPlayer = nullptr);
    void TravelToMuseum();

    FTimerHandle TravelTimer;
    bool bTravelRequested = false;
};
