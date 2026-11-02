#include "UI/CatchMenuGameMode.h"
#include "UI/CatchMainMenuWidget.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

ACatchMenuGameMode::ACatchMenuGameMode()
{
    // 메뉴에서는 기본 플레이어 캐릭터를 생성하지 않는다.
    DefaultPawnClass = nullptr;
}

void ACatchMenuGameMode::BeginPlay()
{
    Super::BeginPlay();

    // 첫 번째 플레이어 컨트롤러를 가져온다.
    APlayerController* PC =
        GetWorld()->GetFirstPlayerController();

    // 컨트롤러가 없거나 로컬 플레이어가 아니면 생성하지 않는다.
    if (!PC || !PC->IsLocalController())
    {
        return;
    }

    // 기존 WBP_MainMenu 블루프린트의 생성 클래스를 불러온다.
    UClass* MenuClass = LoadClass<UCatchMainMenuWidget>(
        nullptr,
        TEXT(
            "/Game/Chanho/UI/"
            "WBP_MainMenu.WBP_MainMenu_C"
        )
    );

    if (!MenuClass)
    {
        return;
    }

    // 불러온 클래스를 사용해 실제 메뉴 위젯 인스턴스를 생성한다.
    if (UCatchMainMenuWidget* Menu =
        CreateWidget<UCatchMainMenuWidget>(PC, MenuClass))
    {
        // 화면에 위젯을 추가한다.
        Menu->AddToViewport();

        // UI를 클릭할 수 있도록 마우스 커서를 표시한다.
        PC->bShowMouseCursor = true;

        // 플레이어 입력을 UI 전용으로 설정한다.
        FInputModeUIOnly Mode;

        // 입력 포커스를 메뉴 위젯에 전달한다.
        Mode.SetWidgetToFocus(Menu->TakeWidget());

        // 마우스가 게임 창 내부에 고정되지 않도록 설정한다.
        Mode.SetLockMouseToViewportBehavior(
            EMouseLockMode::DoNotLock
        );

        PC->SetInputMode(Mode);

        // 위젯을 화면에 추가한 뒤 기본 메뉴와 버튼 포커스를 설정한다.
        Menu->ShowMenuPage(0);
    }
}