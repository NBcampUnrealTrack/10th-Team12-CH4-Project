#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameMode/CITypes.h"
#include "CILightingManager.generated.h"


class ULightComponentBase;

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
	void HandlePhaseChanged(ECIMatchPhase NewPhase); // 단계 바뀌면 호출

	void SetLevelLightsEnabled(bool bEnabled); // 레벨라이트 끄기/켜기

	UPROPERTY(EditAnywhere, Category = "Lighting")
	FName LevelLightTag = TEXT("LevelLight");

	UPROPERTY()
	TArray<TObjectPtr<ULightComponentBase>> LevelLights;

	FTimerHandle BindRetryTimerHandle;
};
