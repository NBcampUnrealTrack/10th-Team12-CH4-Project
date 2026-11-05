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

	// 포기한 플레이어는 RPC를 보낸 컨트롤러로 서버에서 확인함
	UFUNCTION(Server, Reliable)
	void ServerForfeitMatch();


protected:

	virtual void SetupInputComponent() override;
};