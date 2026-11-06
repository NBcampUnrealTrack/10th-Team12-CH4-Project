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

    // 서버가 목적지 맵의 플레이어 초기화를 마친 뒤 준비 확인을 요청.
    UFUNCTION(Client, Reliable)
    void ClientBeginMatchEntryCheck();

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	// 포기한 플레이어는 RPC를 보낸 컨트롤러로 서버에서 확인함
	UFUNCTION(Server, Reliable)
	void ServerForfeitMatch();


protected:

	virtual void SetupInputComponent() override;
private:
    // 접속을 요청하는 Controller와 Pawn, State를 확인하는 함수.
    void CheckLocalMatchEntry();

    // 서버에 접속 응답을 요청하는 함수.
    UFUNCTION(Server, Reliable)
    void ServerReportMatchEntry(APawn* ReadyPawn);
    // 서버 접속 후 서버 접속 TimerHandle을 Clear하는 함수.
    UFUNCTION(Client, Reliable)
    void ClientConfirmMatchEntry(APawn* ReadyPawn);

    // 접속을 확인하기 위한 TimerHandle.
    FTimerHandle MatchEntryCheckTimer;
};