#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CILobbyPlayerController.generated.h"

class UCatchLobbyWidget;

/** Local lobby presentation; role selection uses the existing CIPlayerState RPC. */
UCLASS()
class CATCH_IT_API ACILobbyPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ACILobbyPlayerController();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
    UPROPERTY(EditDefaultsOnly, Category="Lobby")
    TSoftClassPtr<UCatchLobbyWidget> LobbyWidgetClass;

private:
    UPROPERTY(Transient)
    TObjectPtr<UCatchLobbyWidget> LobbyWidget;
};
