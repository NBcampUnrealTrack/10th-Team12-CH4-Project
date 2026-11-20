#include "UI/CIOpeningPlaybackComponent.h"
#include "Catch_ItPlayerController.h"
#include "UI/CIMatchHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "DefaultLevelSequenceInstanceData.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "LevelSequenceActor.h"
#include "LevelSequence.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieScenePossessable.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Pawn.h"

namespace CIOpening
{
    // 실제 박물관과 겹치지 않는 곳에 연출 전용 장면을 로딩함
    const FVector StageOffset(30000.0, 30000.0, 0.0);
}

UCIOpeningPlaybackComponent::UCIOpeningPlaybackComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    // 평소에는 Tick을 끄고 컷신 준비부터 종료까지만 사용함
    PrimaryComponentTick.bStartWithTickEnabled = false;
    CaptureMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Chanho/Cinematics/L_Arrest.L_Arrest")));
    TimeOverNoticeMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Chanho/Cinematics/Art/M_TimeOverNotice.M_TimeOverNotice")));
    EscapeMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Chanho/Cinematics/L_Escape.L_Escape")));
    HidingCaptureMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Chanho/Cinematics/L_HidingCapture.L_HidingCapture")));
    StageMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Chanho/Cinematics/L_MatchOpeningStage.L_MatchOpeningStage")));
}

ACatch_ItPlayerController* UCIOpeningPlaybackComponent::Controller() const
{
    return Cast<ACatch_ItPlayerController>(GetOwner());
}

void UCIOpeningPlaybackComponent::Prepare()
{
    PrepareScene(false);
}

void UCIOpeningPlaybackComponent::PrepareHidingCapture(bool bPersonal)
{
    if (bActive) Finish();
    bPersonalCapture = bPersonal;
    PrepareScene(true);
}

void UCIOpeningPlaybackComponent::PrepareEscape()
{
    PrepareScene(false, true);
}

void UCIOpeningPlaybackComponent::PrepareCapture(bool bTimeOver)
{
    bCaptureTimeOver = bTimeOver;
    PrepareScene(false, false, true);
}

void UCIOpeningPlaybackComponent::PrepareScene(bool bForHidingCapture, bool bForEscape, bool bForCapture)
{
    ACatch_ItPlayerController* PC = Controller();
    // 다른 플레이어의 컨트롤러나 중복 준비 요청은 처리하지 않음
    if (!PC || !PC->IsLocalController() || bActive) return;
    bCaptureActive = bForCapture;
    if (bForCapture) bCaptureFinished = false;
    bEscapeActive = bForEscape;
    if (bForEscape) bEscapeFinished = false;
    bHidingCaptureActive = bForHidingCapture;
    if (bForHidingCapture) bHidingCaptureFinished = false;
    bActive = true;
    bReportedReady = bPlaying = false;
    StartAt = -1.0;
    LoadStartedAt = GetWorld()->GetTimeSeconds();
    // 원래 카메라와 커서 상태를 저장해야 컷신 뒤에 같은 화면으로 돌아갈 수 있음
    PreviousViewTarget = PC->GetViewTarget();
    bPreviousCursor = PC->bShowMouseCursor;
    if (ACIMatchHUD* HUD = Cast<ACIMatchHUD>(PC->GetHUD())) HUD->SetOpeningPresentation(true);
    // UI Only로 F, 공격 같은 게임 입력도 막음. 월드 자체는 일시정지하지 않음
    PC->SetInputMode(FInputModeUIOnly());
    PC->SetIgnoreMoveInput(true);
    PC->SetIgnoreLookInput(true);
    PC->SetShowMouseCursor(false);
    if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, .15f, FLinearColor::Black, false, true);
    // 맵을 갈아타지 않고 같은 월드의 떨어진 위치에 장면을 비동기로 추가함
    bool bSuccess = false;
    Stage = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(this, bForCapture ? CaptureMap : (bForEscape ? EscapeMap : (bForHidingCapture ? HidingCaptureMap : StageMap)), CIOpening::StageOffset, FRotator::ZeroRotator, bSuccess);
    SetComponentTickEnabled(true);
    // 로딩 요청부터 실패하면 서버가 기다리지 않도록 실패 응답을 보냄
    if (!bSuccess)
    {
        bReportedReady = true;
        PC->ServerReportOpeningReady(false, bPersonalCapture);
    }
}

bool UCIOpeningPlaybackComponent::BindStage()
{
    // 파일만 읽은 상태가 아니라 장면이 실제로 표시 가능한 상태인지 확인함
    if (!Stage || !Stage->IsLevelVisible() || !Stage->GetLoadedLevel()) return false;
    ULevel* Level = Stage->GetLoadedLevel();
    TMap<FString, UObject*> Actors;
    for (AActor* Actor : Level->Actors)
    {
        if (!IsValid(Actor)) continue;
        // 시간 초과도 같은 장면을 쓰되 표지 재질만 바꿈. 공유 에셋은 건드리지 않음
        if (bCaptureActive && bCaptureTimeOver && Actor->ActorHasTag(TEXT("CIOpening_Capture_Notice")))
            if (UStaticMeshComponent* Mesh = Actor->FindComponentByClass<UStaticMeshComponent>())
                if (UMaterialInterface* Material = TimeOverNoticeMaterial.LoadSynchronous()) Mesh->SetMaterial(0, Material);
        if (ALevelSequenceActor* Candidate = Cast<ALevelSequenceActor>(Actor)) SequenceActor = Candidate;
        // 에디터 액터 라벨 대신 저장된 태그를 써서 패키징 후에도 대상을 찾음
        // 두 캐릭터가 있는 컷신도 각 메시 컴포넌트에 저장한 태그로 따로 연결함
        TInlineComponentArray<UActorComponent*> Components(Actor);
        for (UActorComponent* Component : Components)
        {
            for (FName Tag : Component->ComponentTags)
            {
                FString Name = Tag.ToString();
                if (Name.RemoveFromStart(TEXT("CIOpening_"))) Actors.Add(Name, Component);
            }
        }
        for (FName Tag : Actor->Tags)
        {
            FString Name = Tag.ToString();
            if (Name.RemoveFromStart(TEXT("CIOpening_"))) Actors.Add(Name, Actor);
        }
    }
    if (!SequenceActor || !SequenceActor->GetSequencePlayer() || !SequenceActor->GetSequence()) return false;
    // 원래 미리보기 맵의 액터 대신 이번에 로딩한 액터로 연결함. 공유 에셋은 바꾸지 않음
    int32 BoundCount = 0;
    for (const FMovieSceneBinding& Binding : SequenceActor->GetSequence()->GetMovieScene()->GetBindings())
    {
        // 애니메이션과 조명 밝기 트랙은 액터가 아니라 해당 컴포넌트에 연결해야 함
        // 시퀀서에서 바꾼 이름은 Possessable에 저장됨. 트랙의 예전 이름과 다를 수 있음
        const FMovieScenePossessable* Possessable = SequenceActor->GetSequence()->GetMovieScene()->FindPossessable(Binding.GetObjectGuid());
        const FString TargetName = Possessable ? Possessable->GetName() : Binding.GetName();
        UObject* Target = Actors.FindRef(TargetName);
        if (!Target) Target = Actors.FindRef(Binding.GetName());
        if (!Target && Binding.GetName().Contains(TEXT("SkeletalMeshComponent"))) { if (AActor* Actor = Cast<AActor>(Actors.FindRef(TEXT("Opening_Thief")))) Target = Actor->FindComponentByClass<USkeletalMeshComponent>(); }
        if (!Target && Binding.GetName().Contains(TEXT("PointLightComponent"))) { if (AActor* Actor = Cast<AActor>(Actors.FindRef(TEXT("Alarm_Red")))) Target = Actor->FindComponentByClass<UPointLightComponent>(); }
        if (!Target) continue;
        FMovieSceneObjectBindingID ID;
        ID.SetGuid(Binding.GetObjectGuid());
        SequenceActor->BindingOverrides->SetBinding(ID, {Target}, false);
        ++BoundCount;
    }
    SequenceActor->bOverrideInstanceData = true;
    UDefaultLevelSequenceInstanceData* Data = NewObject<UDefaultLevelSequenceInstanceData>(SequenceActor);
    // 카메라와 캐릭터의 위치 키도 로딩한 장면 위치만큼 함께 옮김
    Data->TransformOrigin = FTransform(CIOpening::StageOffset);
    SequenceActor->DefaultInstanceData = Data;
    UE_LOG(LogTemp, Display, TEXT("[Opening] Local stage ready: %d bindings"), BoundCount);
    // 이 개수 검사는 최소 연결 여부만 확인함. 트랙 구성을 바꾸면 기준도 확인해야 함
    return BoundCount >= 7;
}

void UCIOpeningPlaybackComponent::PlayAt(double ServerStartTime)
{
    if (bActive && bReportedReady && SequenceActor) StartAt = ServerStartTime;
}

void UCIOpeningPlaybackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    ACatch_ItPlayerController* PC = Controller();
    if (!bActive || !PC) return;
    // HUD가 준비 RPC보다 늦게 생성된 경우에도 컷신 중에는 가림
    if (ACIMatchHUD* HUD = Cast<ACIMatchHUD>(PC->GetHUD())) HUD->SetOpeningPresentation(true);
    if (!bReportedReady)
    {
        if (BindStage())
        {
            bReportedReady = true;
            PC->ServerReportOpeningReady(true, bPersonalCapture);
        }
        // 로컬에서는 18초 후 실패를 알림. 서버에도 별도 20초 대기 제한이 있음
        else if (GetWorld()->GetTimeSeconds() - LoadStartedAt > 18.0)
        {
            bReportedReady = true;
            PC->ServerReportOpeningReady(false, bPersonalCapture);
        }
    }
    // PC마다 다른 로컬 시작 시간이 아니라 동기화된 서버 시각을 비교함
    const AGameStateBase* State = GetWorld()->GetGameState();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    if (!bPlaying && StartAt >= 0.0 && Now >= StartAt && SequenceActor)
    {
        bPlaying = true;
        ULevelSequencePlayer* Player = SequenceActor->GetSequencePlayer();
        // 늦게 받은 재생 RPC도 서버 시각 기준으로 같은 위치부터 보여줌
        Player->SetPlaybackPosition(FMovieSceneSequencePlaybackParams(static_cast<float>(Now - StartAt), EUpdatePositionMethod::Jump));
        Player->Play();
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, .15f, FLinearColor::Black, false, false);
        UE_LOG(LogTemp, Display, TEXT("[Opening] Local playback started at server %.3f"), Now);
    }
}

void UCIOpeningPlaybackComponent::Finish()
{
    // 종료 RPC와 EndPlay가 연속으로 와도 입력 잠금을 두 번 풀지 않음
    if (!bActive) return;
    // 결과창을 먼저 띄우지 않도록 종료 RPC를 받은 뒤 완료 상태로 바꿈
    if (bCaptureActive) bCaptureFinished = true;
    bCaptureActive = false;
    if (bEscapeActive) bEscapeFinished = true;
    bEscapeActive = false;
    if (bHidingCaptureActive) bHidingCaptureFinished = true;
    bHidingCaptureActive = false;
    bActive = false;
    bPersonalCapture = false;
    SetComponentTickEnabled(false);
    if (SequenceActor && SequenceActor->GetSequencePlayer()) SequenceActor->GetSequencePlayer()->Stop();
    if (ACatch_ItPlayerController* PC = Controller(); PC && PC->IsLocalController())
    {
        PC->SetViewTarget(PreviousViewTarget.IsValid() ? PreviousViewTarget.Get() : PC->GetPawn());
        PC->SetIgnoreMoveInput(false);
        PC->SetIgnoreLookInput(false);
        FInputModeGameAndUI Input;
        Input.SetHideCursorDuringCapture(false);
        Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Input);
        PC->SetShowMouseCursor(bPreviousCursor);
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->StopCameraFade();
        if (ACIMatchHUD* HUD = Cast<ACIMatchHUD>(PC->GetHUD())) HUD->SetOpeningPresentation(false);
    }
    // 숨기기만 하면 메모리에 남으므로 스트리밍 레벨 제거도 요청함
    if (Stage)
    {
        Stage->SetShouldBeVisible(false);
        Stage->SetShouldBeLoaded(false);
        Stage->SetIsRequestingUnloadAndRemoval(true);
    }
    Stage = nullptr;
    SequenceActor = nullptr;
    PreviousViewTarget.Reset();
    UE_LOG(LogTemp, Display, TEXT("[Opening] Local camera and input restored"));
}

void UCIOpeningPlaybackComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    // 컷신 도중 연결을 끊거나 다른 맵으로 이동해도 로컬 상태를 정리함
    Finish();
    Super::EndPlay(Reason);
}
