#include "Controller/CILobbyPlayerController.h"
#include "UI/CatchLobbyWidget.h"

ACILobbyPlayerController::ACILobbyPlayerController()
{
    LobbyWidgetClass = TSoftClassPtr<UCatchLobbyWidget>(FSoftObjectPath(
        TEXT("/Game/YunHongIn/UI/WBP_Lobby.WBP_Lobby_C")));
}

void ACILobbyPlayerController::BeginPlay()
{
    Super::BeginPlay();

    if (!IsLocalController() || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    UClass* WidgetClass = LobbyWidgetClass.LoadSynchronous();

    if (!WidgetClass)
    {
        WidgetClass = UCatchLobbyWidget::StaticClass();
    }

    LobbyWidget = CreateWidget<UCatchLobbyWidget>(this, WidgetClass);

    if (!LobbyWidget)
    {
        return;
    }

    LobbyWidget->AddToViewport();

    FInputModeUIOnly Mode;

    Mode.SetWidgetToFocus(LobbyWidget->TakeWidget());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);

    bShowMouseCursor = true;
}

void ACILobbyPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (LobbyWidget)
    {
        LobbyWidget->RemoveFromParent(); LobbyWidget = nullptr;
    }

    Super::EndPlay(Reason);
}
