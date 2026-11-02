#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CatchMenuGameMode.generated.h"

/**
 * 메뉴 전용 레벨에서 사용하는 GameMode.
 * 캐릭터 대신 메인메뉴 위젯을 화면에 표시한다.
 */
UCLASS()
class CATCH_IT_API ACatchMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACatchMenuGameMode();

protected:
    virtual void BeginPlay() override;
};