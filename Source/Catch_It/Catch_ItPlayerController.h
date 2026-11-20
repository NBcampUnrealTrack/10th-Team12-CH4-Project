// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Catch_ItPlayerController.generated.h"

class UInputMappingContext;
class UCIOpeningPlaybackComponent;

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

	// 관전 중 A/D로 관전 대상 도둑 변경 요청 (Direction: -1 이전, +1 다음). 가능 여부는 서버의 GameMode가 확인함
	UFUNCTION(Server, Reliable)
	void ServerCycleSpectateTarget(int32 Direction);


    // 서버가 준비 완료를 모은 뒤 두 화면의 컷신을 같이 시작함
    UFUNCTION(Client, Reliable)
    void ClientPrepareOpening(); // 소유한 플레이어 화면에서 로딩과 입력 잠금 시작함
    // 은신 발각 결과는 같은 재생 컴포넌트에서 전용 장면을 로딩함
    UFUNCTION(Client, Reliable)
    void ClientPrepareHidingCapture();
    // 중간 은신 체포는 이 컨트롤러만 별도 로딩/종료함. 전체 오프닝 상태를 건드리지 않음
    void BeginPersonalHidingCapture();
    void FinishPersonalHidingCapture();
    bool IsPersonalHidingCaptureActive() const { return bPersonalHidingCapture; }
    UFUNCTION(Client, Reliable)
    void ClientPreparePersonalHidingCapture();
    // 탈출 성공을 본인 화면의 컷신 컴포넌트에 전달함
    UFUNCTION(Client, Reliable)
    void ClientPrepareEscape();
    // 일반 체포와 시간 초과 연출을 본인 화면에 준비함
    UFUNCTION(Client, Reliable)
    void ClientPrepareCapture(bool bTimeOver);
    UFUNCTION(Client, Reliable)
    void ClientPlayOpening(double ServerStartTime); // 서버가 정한 시각에 맞춰 로컬 시퀀서 재생함
    UFUNCTION(Client, Reliable)
    void ClientFinishOpening(); // 내 카메라, HUD, 입력 상태를 복구함
    UFUNCTION(Server, Reliable)
    void ServerReportOpeningReady(bool bSuccess, bool bPersonal = false); // 내 로딩 성공 여부만 서버에 전달함

protected:
    UPROPERTY(VisibleAnywhere, Category="Opening")
    TObjectPtr<UCIOpeningPlaybackComponent> OpeningPlayback;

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
    FTimerHandle PersonalCaptureTimer;
    bool bPersonalHidingCapture = false;
    bool bPersonalCaptureReady = false;
    TWeakObjectPtr<APawn> PersonalCapturePawn;
    FIntPoint PersonalCaptureMovement = FIntPoint::ZeroValue;

	// 관전 대상 변경 키 입력 (A: 이전 도둑, D: 다음 도둑)
	void OnSpectatePrevPressed();
	void OnSpectateNextPressed();
	// 지금 관전 중일 때만 서버에 변경 요청을 보냄
	void RequestSpectateCycle(int32 Direction);
};