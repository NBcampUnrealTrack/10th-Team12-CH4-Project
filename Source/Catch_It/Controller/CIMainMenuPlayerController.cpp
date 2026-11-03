// CIMainMenuPlayerController.cpp


#include "Controller/CIMainMenuPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "UI/CatchMainMenuWidget.h"
#include "Kismet/GameplayStatics.h"

void ACIMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController() == false)
	{
		return;
	}

	if (IsValid(MainMenuUIClass) == true)
	{
		if (UCatchMainMenuWidget* MainMenu = CreateWidget<UCatchMainMenuWidget>(this, MainMenuUIClass))
		{
			// 위젯의 접속 요청을 컨트롤러의 JoinServer에 연결한다.
			MainMenu->OnServerConnectionRequested.AddDynamic(
				this,
				&ACIMainMenuPlayerController::JoinServer
			);

			MainMenu->AddToViewport();

			FInputModeUIOnly Mode;

			// 입력 포커스를 메뉴 위젯에 전달한다.
			Mode.SetWidgetToFocus(MainMenu->TakeWidget());

			// 마우스가 게임 창 내부에 고정되지 않도록 설정한다.
			Mode.SetLockMouseToViewportBehavior(
				EMouseLockMode::DoNotLock
			);

			SetInputMode(Mode);

			bShowMouseCursor = true;
			MainMenu->ShowMenuPage(0);
		}
	}
}

void ACIMainMenuPlayerController::JoinServer(const FString& ServerAddress)
{
	if (!IsLocalController() || ServerAddress.IsEmpty())
	{
		return;
	}

	ClientTravel(ServerAddress, TRAVEL_Absolute);
}