// CILobbyPlayerController.cpp


#include "Controller/CILobbyPlayerController.h"
#include "UI/CatchLobbyWidget.h"

void ACILobbyPlayerController::BeginPlay()
{
    Super::BeginPlay();

	// 로컬 플레이어 컨트롤러가 아니거나, 전용 서버에서 실행 중인 경우, 로비 화면 UI를 생성하지 않는다.
    if (!IsLocalController() || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

	// 로비 화면 UI 클래스가 지정되지 않은 경우, 로비 화면 UI를 생성하지 않는다.
    if (!LobbyWidgetClass)
    {
        return;
    }

	// 로비 화면 UI 인스턴스를 생성하고, 뷰포트에 추가.
    LobbyWidgetInstance = CreateWidget<UCatchLobbyWidget>(this, LobbyWidgetClass);
    if (!LobbyWidgetInstance)
    {
        return;
    }

    LobbyWidgetInstance->AddToViewport();

    FInputModeUIOnly Mode;

	// 로비 화면 UI를 포커스 대상으로 설정.
    Mode.SetWidgetToFocus(LobbyWidgetInstance->TakeWidget());
	// 마우스 커서를 뷰포트에 고정하지 않도록 설정.
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);

    SetInputMode(Mode);
    bShowMouseCursor = true;
}

void ACILobbyPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (LobbyWidgetInstance)
    {
		// 로비 화면 UI 인스턴스를 뷰포트에서 제거하고, 인스턴스를 해제.
        LobbyWidgetInstance->RemoveFromParent();
        LobbyWidgetInstance = nullptr;
    }

    Super::EndPlay(Reason);
}
