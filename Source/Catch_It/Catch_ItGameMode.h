// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameMode/CIGameModeBase.h"
#include "Catch_ItGameMode.generated.h"

/**
 *  Simple Game Mode for a top-down perspective game
 *  Sets the default gameplay framework classes
 *  Check the Blueprint derived class for the set values
 */
UCLASS(abstract)
class ACatch_ItGameMode : public ACIGameModeBase
{
	GENERATED_BODY()

public:

	/** Constructor */
	ACatch_ItGameMode();
};



