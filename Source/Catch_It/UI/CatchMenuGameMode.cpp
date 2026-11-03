#include "UI/CatchMenuGameMode.h"
#include "UI/CatchMainMenuWidget.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

ACatchMenuGameMode::ACatchMenuGameMode()
{
    // 메뉴에서는 기본 플레이어 캐릭터를 생성하지 않는다.
    DefaultPawnClass = nullptr;
}