#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CILobbyGameMode.generated.h"

/** Dedicated lobby only: no gameplay HUD, automatic match start or role assignment. */
UCLASS()
class CATCH_IT_API ACILobbyGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACILobbyGameMode();

};
