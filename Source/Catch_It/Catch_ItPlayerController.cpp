#include "Catch_ItPlayerController.h"
#include "UI/CIOpeningPlaybackComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
// Copyright Epic Games, Inc. All Rights Reserved.

#include "Engine/World.h"
#include "GameMode/CIGameModeBase.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameMode/CIGameModeBase.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "TimerManager.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"


ACatch_ItPlayerController::ACatch_ItPlayerController()
{
	// 마우스 커서를 항상 표시한다.
	bShowMouseCursor = true;

	DefaultMouseCursor = EMouseCursor::Default;
    // 기존 게임 입력 코드와 컷신 화면 처리를 분리해서 보관함
    OpeningPlayback = CreateDefaultSubobject<UCIOpeningPlaybackComponent>(TEXT("OpeningPlayback"));
}

void ACatch_ItPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	// 메인 메뉴에서 UI Only로 설정되어 있던 입력 모드를 게임 플레이용 Game Only 모드로 되돌린다.

	// [수정] Game Only + 마우스 커서 표시 조합에서
	// 좌클릭 입력이 누락될 가능성이 있어 Game and UI 모드로 변경한다.
	FInputModeGameAndUI GameInputMode;

	// 마우스를 클릭하는 동안에도 커서가 숨겨지지 않도록 한다.
	GameInputMode.SetHideCursorDuringCapture(false);

	// 탑다운 게임이므로 마우스 이동 범위를 강제로 잠그지 않는다.
	GameInputMode.SetLockMouseToViewportBehavior(
		EMouseLockMode::DoNotLock
	);

	// 변경한 입력 모드를 적용한다.
	SetInputMode(GameInputMode);

	// 마우스 커서 위치를 이용해 캐릭터가 바라보는 방향을 계산하기 때문에 Game Only 상태에서도 마우스 커서는 계속 표시한다.
	SetShowMouseCursor(true);

	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[PlayerController] Game and UI Input Mode Applied")
	);
}

void ACatch_ItPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	/**
	 * Enhanced Input Mapping Context는
	 * 실제 키보드/마우스를 가지고 있는 로컬 플레이어에게만 등록한다.
	 *
	 * 멀티플레이 환경에서 다른 플레이어의 Controller에
	 * 내 키보드 입력이 등록되는 것을 방지한다.
	 */
	if (!IsLocalPlayerController())
	{
		return;
	}


	/**
	 * 현재 LocalPlayer에서
	 * Enhanced Input Subsystem을 가져온다.
	 */
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(
			GetLocalPlayer()
		);


	if (InputSubsystem && DefaultMappingContext)
	{
		/**
		 * 기본 Mapping Context 등록.
		 */
		InputSubsystem->AddMappingContext(
			DefaultMappingContext,
			0
		);
	}

	// 관전 대상 변경 키 (A: 이전 도둑, D: 다음 도둑)
	// bConsumeInput = false: 이 키를 여기서 소비하지 않아서, 관전 중이 아닐 때의 A/D 이동 입력에 영향을 주지 않음
	if (InputComponent)
	{
		FInputKeyBinding& PrevBinding = InputComponent->BindKey(EKeys::A, IE_Pressed, this, &ThisClass::OnSpectatePrevPressed);
		PrevBinding.bConsumeInput = false;

		FInputKeyBinding& NextBinding = InputComponent->BindKey(EKeys::D, IE_Pressed, this, &ThisClass::OnSpectateNextPressed);
		NextBinding.bConsumeInput = false;
	}
}

void ACatch_ItPlayerController::OnSpectatePrevPressed()
{
	RequestSpectateCycle(-1);
}

void ACatch_ItPlayerController::OnSpectateNextPressed()
{
	RequestSpectateCycle(1);
}

void ACatch_ItPlayerController::RequestSpectateCycle(int32 Direction)
{
	const ACIPlayerState* State = GetPlayerState<ACIPlayerState>();
	const ACIGameStateBase* MatchState = GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;
	if (!State || !MatchState)
	{
		return;
	}

	// 관전 중일 때만 요청 (평소 A/D 이동 중에는 서버로 보내지 않음). 최종 판단은 서버의 GameMode가 다시 함
	const bool bPoliceSpectating = State->PlayerRole == ECIPlayerRole::Police && MatchState->Phase == ECIMatchPhase::Hiding;
	const bool bThiefSpectating = State->PlayerRole == ECIPlayerRole::Thief && !GetPawn() &&
		(MatchState->Phase == ECIMatchPhase::Hiding ||
		 MatchState->Phase == ECIMatchPhase::PreChase ||
		 MatchState->Phase == ECIMatchPhase::Chasing);
	if (!bPoliceSpectating && !bThiefSpectating)
	{
		return;
	}

	ServerCycleSpectateTarget(Direction);
}

void ACatch_ItPlayerController::ServerCycleSpectateTarget_Implementation(int32 Direction)
{
	// 값 범위를 -1, +1로 제한 (조작된 값 방지)
	const int32 ClampedDirection = FMath::Clamp(Direction, -1, 1);

	if (ACIGameModeBase* Mode = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		Mode->CycleSpectateTarget(this, ClampedDirection);
	}
}

void ACatch_ItPlayerController::ClientBeginMatchEntryCheck_Implementation()
{
	// 클라이언트 본인 인지 확인.
	if (!IsLocalController())
	{
		return;
	}

    // BeginPlay 시점에는 폰이나 PlayerState 복제가 아직 끝나지 않았을 수 있다.
    GetWorldTimerManager().SetTimer(MatchEntryCheckTimer, this,
        &ThisClass::CheckLocalMatchEntry, 0.2f, true);
}

void ACatch_ItPlayerController::CheckLocalMatchEntry()
{
	// 플레이어 캐릭터 Pawn을 저장.
    APawn* LocalPawn = GetPawn();

	// 본인의 Controller가 아니거나, 아직 게임에 진입이 되지 않았는지 확인.
	// 플레이어 캐릭터 Pawn이 유효하지 않거나, 플레이어 캐릭터 Pawn이 준비완료 되지 않았는지 확인.
	// 플레이어 캐릭터 Pawn이 본인의 Pawn이 아닌지 확인.
    if (!IsLocalController() || !HasActorBegunPlay() || !IsValid(LocalPawn) ||
        !LocalPawn->HasActorBegunPlay() || LocalPawn->GetController() != this)
    {
        return;
    }

	const ACIPlayerState* State = GetPlayerState<ACIPlayerState>();
	const ACIGameStateBase* MatchState = GetWorld()->GetGameState<ACIGameStateBase>();

	// PlayerState와 GameState가 유효한지 확인.
	// Player에게 역할이 적용 되어있는지 확인.
	if (!IsValid(State) || !IsValid(MatchState) ||
		(State->PlayerRole != ECIPlayerRole::Police && State->PlayerRole != ECIPlayerRole::Thief))
	{
		return;
	}

	// 서버에 접속 응답 시도.
    ServerReportMatchEntry(LocalPawn);
}

void ACatch_ItPlayerController::ServerReportMatchEntry_Implementation(APawn* ReadyPawn)
{
	// 서버 접속이 완료 되지 않았을 경우.
	if (!IsValid(ReadyPawn) || ReadyPawn != GetPawn() || ReadyPawn->GetController() != this)
	{
		return;
	}

    if (ACIGameModeBase* MatchMode = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
    {
        if (MatchMode->NotifyPlayerEnteredMatch(this))
        {
			// 서버 접속 확인을 종료.
            ClientConfirmMatchEntry(ReadyPawn);
        }
    }
}

void ACatch_ItPlayerController::ClientConfirmMatchEntry_Implementation(APawn* ReadyPawn)
{
    if (IsValid(ReadyPawn) && ReadyPawn == GetPawn())
    {
		// 접속 확인이 완료되면 서버 접속 TimerHandle을 Clear.
        GetWorldTimerManager().ClearTimer(MatchEntryCheckTimer);
    }
}

void ACatch_ItPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 서버에 접속이 완료되기 전에 접속을 해제할 경우, TimerHandle을 Clear.
    GetWorldTimerManager().ClearTimer(MatchEntryCheckTimer);
    Super::EndPlay(EndPlayReason);
}

void ACatch_ItPlayerController::ServerForfeitMatch_Implementation()
{
	if (ACIGameModeBase* Mode = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		Mode->ReportForfeit(this);
	}
}

// Client RPC는 이 컨트롤러를 소유한 화면에서만 실행됨. 서버 전체를 멈추지 않음
void ACatch_ItPlayerController::ClientPrepareOpening_Implementation()
{
    if (OpeningPlayback) OpeningPlayback->Prepare();
}

void ACatch_ItPlayerController::ClientPlayOpening_Implementation(double ServerStartTime)
{
    // 재생 위치 계산은 컴포넌트에 맡기고 컨트롤러는 RPC 전달만 담당함
    if (OpeningPlayback) OpeningPlayback->PlayAt(ServerStartTime);
}

void ACatch_ItPlayerController::ClientFinishOpening_Implementation()
{
    if (OpeningPlayback) OpeningPlayback->Finish();
}

void ACatch_ItPlayerController::ServerReportOpeningReady_Implementation(bool bSuccess, bool bPersonal)
{
    // 이전 개인 컷신의 늦은 응답이 전체 컷신 준비 완료로 섞이지 않게 구분함
    if (bPersonal)
    {
        if (!bPersonalHidingCapture || bPersonalCaptureReady) return;
        bPersonalCaptureReady = true;
        if (!bSuccess) { FinishPersonalHidingCapture(); return; }
        const AGameStateBase* State = GetWorld()->GetGameState();
        const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
        ClientPlayOpening(Now + .2);
        GetWorldTimerManager().SetTimer(PersonalCaptureTimer, this, &ThisClass::FinishPersonalHidingCapture, 4.2f, false);
        return;
    }
    // RPC를 보낸 컨트롤러가 이번 경기 참가자인지는 GameMode에서 확인함
    if (ACIGameModeBase* Mode = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
        Mode->NotifyOpeningReady(this, bSuccess);
}

void ACatch_ItPlayerController::ClientPrepareHidingCapture_Implementation()
{
    // 어느 화면에서 준비 요청을 받았는지 로그로 확인함
    UE_LOG(LogTemp, Display, TEXT("[HidingCapture] Prepare received: %s local=%s component=%s"),
        *GetPathName(), IsLocalController() ? TEXT("true") : TEXT("false"), *GetNameSafe(OpeningPlayback));
    if (OpeningPlayback) OpeningPlayback->PrepareHidingCapture();
}

void ACatch_ItPlayerController::ClientPrepareEscape_Implementation()
{
    // 승패는 서버에서 확정된 상태임. 여기서는 화면 연출만 준비함
    if (OpeningPlayback) OpeningPlayback->PrepareEscape();
}

void ACatch_ItPlayerController::ClientPrepareCapture_Implementation(bool bTimeOver)
{
    // 서버가 확정한 종료 사유는 안내 문구를 고르는 데만 씀
    if (OpeningPlayback) OpeningPlayback->PrepareCapture(bTimeOver);
}

void ACatch_ItPlayerController::BeginPersonalHidingCapture()
{
    if (!HasAuthority() || bPersonalHidingCapture) return;
    bPersonalHidingCapture = true;
    bPersonalCaptureReady = false;
    PersonalCapturePawn = GetPawn();
    if (ACharacter* CutsceneCharacter = Cast<ACharacter>(GetPawn()))
    {
        UCharacterMovementComponent* Movement = CutsceneCharacter->GetCharacterMovement();
        PersonalCaptureMovement = FIntPoint(Movement->MovementMode, Movement->CustomMovementMode);
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
    }
    GetWorldTimerManager().SetTimer(PersonalCaptureTimer, this, &ThisClass::FinishPersonalHidingCapture, 20.f, false);
    ClientPreparePersonalHidingCapture();
}

void ACatch_ItPlayerController::ClientPreparePersonalHidingCapture_Implementation()
{
    if (OpeningPlayback) OpeningPlayback->PrepareHidingCapture(true);
}

void ACatch_ItPlayerController::FinishPersonalHidingCapture()
{
    if (!HasAuthority() || !bPersonalHidingCapture) return;
    bPersonalHidingCapture = false;
    GetWorldTimerManager().ClearTimer(PersonalCaptureTimer);
    if (ACharacter* CutsceneCharacter = Cast<ACharacter>(PersonalCapturePawn.Get()); CutsceneCharacter && CutsceneCharacter == GetPawn())
        CutsceneCharacter->GetCharacterMovement()->SetMovementMode(static_cast<EMovementMode>(PersonalCaptureMovement.X), static_cast<uint8>(PersonalCaptureMovement.Y));
    PersonalCapturePawn.Reset();
    ClientFinishOpening();
    if (ACIGameModeBase* Mode = GetWorld()->GetAuthGameMode<ACIGameModeBase>()) Mode->RefreshAfterPersonalCutscene();
}
