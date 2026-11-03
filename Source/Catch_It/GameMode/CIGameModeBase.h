//게임 스테이트, 플레이어 스테이트 설정하는 클래스
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CIGameModeBase.generated.h"


UCLASS()
class CATCH_IT_API ACIGameModeBase : public AGameModeBase
{
	GENERATED_BODY()
	
public:
	ACIGameModeBase();
	virtual void PostLogin(APlayerController* NewPlayer) override;
};
