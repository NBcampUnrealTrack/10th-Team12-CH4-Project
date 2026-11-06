#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameMode/CITypes.h"
#include "CILightingManager.generated.h"


class ULightComponent;

UCLASS()
class CATCH_IT_API ACILightingManager : public AActor
{
	GENERATED_BODY()
	
public:	
	ACILightingManager();

protected:
	virtual void BeginPlay() override;

	void TryBindToGameState(); // GameState가 준비될 때까지 재시도

	UFUNCTION()
	void HandlePhaseChanged(ECIMatchPhase NewPhase); // 
};
