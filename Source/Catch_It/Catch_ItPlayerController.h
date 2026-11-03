// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Catch_ItPlayerController.generated.h"

class UInputMappingContext;

UCLASS(abstract)
class ACatch_ItPlayerController : public APlayerController
{
	GENERATED_BODY()


protected:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* DefaultMappingContext;

	virtual void BeginPlay() override;

public:

	ACatch_ItPlayerController();


protected:

	virtual void SetupInputComponent() override;
};