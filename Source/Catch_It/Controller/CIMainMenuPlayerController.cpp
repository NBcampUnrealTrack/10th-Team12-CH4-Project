// CIMainMenuPlayerController.cpp


#include "Controller/CIMainMenuPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "UI/CatchMainMenuWidget.h"
#include "Kismet/GameplayStatics.h"

void ACIMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// 클라이언트에서 플레이어의 Player Controller인지 확인.
	// 로컬 컨트롤러가 아닌 경우, 메뉴를 표시하지 않는다.
	if (IsLocalController() == false)
	{
		return;
	}

	// 메뉴 UI 클래스가 유효한지 확인하고, 유효하다면 위젯을 생성.
	if (IsValid(MainMenuUIClass) == true)
	{
		if (UCatchMainMenuWidget* MainMenu = CreateWidget<UCatchMainMenuWidget>(this, MainMenuUIClass))
		{
			// MainMenu에서 플레이어가 입력한 서버의 IP 주소를 받기 위해 Delegate에 JoinServer를 연결.
			MainMenu->OnServerConnectionRequested.AddDynamic(
				this,
				&ACIMainMenuPlayerController::JoinServer
			);

			// MainMenu UI를 뷰포트에 추가하여 화면에 표시.
			MainMenu->AddToViewport();

			FInputModeUIOnly Mode;

			// 입력 포커스를 메뉴 위젯에 전달.
			Mode.SetWidgetToFocus(MainMenu->TakeWidget());

			// 마우스가 게임 창 내부에 고정되지 않도록 설정.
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
	// 로컬 컨트롤러가 아니거나 서버 주소가 비어있는 경우, 서버 접속을 시도하지 않는다.
	if (!IsLocalController() || ServerAddress.IsEmpty())
	{
		return;
	}

	// 서버에 접속을 시도한다. TRAVEL_Absolute를 사용하여 절대 경로로 이동.
	ClientTravel(ServerAddress, TRAVEL_Absolute);
}