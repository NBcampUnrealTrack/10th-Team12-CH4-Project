#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CIOpeningPlaybackComponent.generated.h"

class UMaterialInterface;
class ULevelStreamingDynamic;
class ALevelSequenceActor;
class ACatch_ItPlayerController;

// 내 화면의 컷신 로딩, 카메라, 입력 복귀만 맡음. 준비 타이머는 서버가 맡음
UCLASS()
class CATCH_IT_API UCIOpeningPlaybackComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCIOpeningPlaybackComponent();
    // 서버의 준비 RPC를 받으면 내 화면을 가리고 컷신 맵 로딩을 시작함
    void Prepare();
    // 은신 발각 결과 연출을 준비함. 승패를 바꾸지는 않음
    void PrepareHidingCapture(bool bPersonal = false);
    // 탈출 성공 결과 장면을 준비함
    void PrepareEscape();
    // 체포와 시간 초과는 같은 동작을 쓰고 안내만 구분함
    void PrepareCapture(bool bTimeOver);
    bool HasFinishedCapture() const { return bCaptureFinished; }
    bool HasFinishedEscape() const { return bEscapeFinished; }
    bool HasFinishedHidingCapture() const { return bHidingCaptureFinished; }
    // 바로 재생하지 않고 전달받은 서버 시작 시각까지 기다림
    void PlayAt(double ServerStartTime);
    // 정상 종료, 로딩 실패, 맵 이동 때 같은 정리 함수를 사용함
    void Finish();
    bool IsOpeningActive() const { return bActive; }
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    // 로딩된 장면의 액터와 컴포넌트를 시퀀서 트랙에 다시 연결함
    void PrepareScene(bool bForHidingCapture, bool bForEscape = false, bool bForCapture = false);
    bool BindStage();
    ACatch_ItPlayerController* Controller() const;
    // 맵 전체를 미리 읽지 않고 경로만 보관함. 실제 로딩은 Prepare에서 시작함
    UPROPERTY(EditDefaultsOnly, Category="Opening")
    TSoftObjectPtr<UWorld> StageMap;
    UPROPERTY(EditDefaultsOnly, Category="Opening")
    TSoftObjectPtr<UWorld> HidingCaptureMap;
    // 탈출문을 통과하는 공통 결과 장면임
    UPROPERTY(EditDefaultsOnly, Category="Opening")
    TSoftObjectPtr<UWorld> EscapeMap;
    UPROPERTY(EditDefaultsOnly, Category="Opening")
    TSoftObjectPtr<UWorld> CaptureMap;
    UPROPERTY(EditDefaultsOnly, Category="Opening")
    TSoftObjectPtr<UMaterialInterface> TimeOverNoticeMaterial;
    UPROPERTY(Transient)
    TObjectPtr<ULevelStreamingDynamic> Stage; // 이번 화면에 로딩한 연출 전용 레벨임
    UPROPERTY(Transient)
    TObjectPtr<ALevelSequenceActor> SequenceActor;
    // 컷신 전 카메라를 기억함. 대상이 사라졌으면 현재 폰으로 복귀함
    TWeakObjectPtr<AActor> PreviousViewTarget;
    bool bCaptureActive = false;
    bool bCaptureFinished = false; // 이 화면의 컷신 종료 응답 뒤에만 결과창을 띄움
    bool bCaptureTimeOver = false;
    bool bEscapeActive = false;
    bool bEscapeFinished = false; // 탈출 결과창은 연출 완료를 기다림
    bool bHidingCaptureActive = false;
    bool bHidingCaptureFinished = false; // HUD는 이 값이 true가 된 뒤 승패 결과창을 띄움
    bool bPersonalCapture = false; // 준비 응답을 전체 경기 오프닝과 구분함
    bool bActive = false;
    bool bReportedReady = false; // Tick에서 준비 응답을 여러 번 보내지 않게 막음
    bool bPlaying = false; // 시작 시각을 지나도 재생은 한 번만 요청함
    bool bPreviousCursor = true;
    double StartAt = -1.0; // 서버 기준 시작 시각임. 음수면 아직 재생 요청을 안 받은 상태임
    double LoadStartedAt = 0.0; // 로딩 제한 시간 확인용 로컬 월드 시각임
};
