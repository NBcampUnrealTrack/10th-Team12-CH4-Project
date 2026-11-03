#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CatchMenuGameMode.generated.h"

// 메뉴 전용 레벨에서 사용하는 GameMode.

UCLASS()
class CATCH_IT_API ACatchMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACatchMenuGameMode();

};