#include "GameMode/CIGameModeBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "UI/CIMatchHUD.h"
#include "UI/CIFurnitureLayoutManager.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "Catch_ItPlayerController.h"
#include "Catch_ItCharacter.h"
#include "GameFramework/Pawn.h"
#include "Instance/CIGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
static TAutoConsoleVariable<int32> CVarCIHUDPreview(
	TEXT("ci.HUDPreview"), 0, TEXT("Enable temporary roles and a countdown in the museum PIE session."));
#endif


ACIGameModeBase::ACIGameModeBase()
{
	//GameModeBase의 멤버 변수들 설정. 이것들을 통해 gamemode가 시작될 때 gamestate 스폰, 플레이어가 접속할 때마다 playerstate 스폰.
	//StaticClass() : 클래스의 정보를 담은 객체 반환.
	GameStateClass = ACIGameStateBase::StaticClass(); 
	PlayerStateClass = ACIPlayerState::StaticClass();
	HUDClass = ACIMatchHUD::StaticClass();
}

ACIGameStateBase* ACIGameModeBase::GetCIGameState() const
{
	return GetGameState<ACIGameStateBase>(); // CIGameState로 캐스팅해서 반환. 실패 시 nullptr
}

void ACIGameModeBase::StartMatch()
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::WaitingForPlayers) // 이미 시작했으면 리턴
	{
		return;
	}

	StartHiding(); // 숨는 시간 시작
}

void ACIGameModeBase::StartHiding()
{
	ACIGameStateBase* CIGameState = GetCIGameState(); // 게임 스테이트 가져오기
	if (!CIGameState) // 안돼있으면 리턴
	{
		return;
	}

    // 두 화면에 가구가 준비되기 전에는 준비 타이머를 시작하지 않음
    if (CIGameState->Phase != ECIMatchPhase::WaitingForPlayers) return;
    if (!ACIFurnitureLayoutManager::AreAllPlayersReady(GetWorld()))
    {
        GetWorldTimerManager().SetTimer(FurnitureReadyTimer, this, &ACIGameModeBase::StartHiding, 0.1f, false);
        return;
    }
    GetWorldTimerManager().ClearTimer(FurnitureReadyTimer);
    // 컷신이 끝나기 전에는 Hiding 단계와 준비 타이머를 시작하지 않음
    if (!bOpeningCompleted)
    {
        if (!bOpeningInProgress) BeginOpening();
        return;
    }
	CIGameState->SetPhase(ECIMatchPhase::Hiding, HidingDuration); // 숨는 시간 시작

	BeginPoliceSpectate(); // 경찰이 도둑 시점으로 관전
	
	GetWorldTimerManager().SetTimer(PhaseTimerHandle, this, &ACIGameModeBase::StartPreChase, static_cast<float>(HidingDuration), false);  // 숨는 시간이 끝나면 StartPreChase 호출
}

void ACIGameModeBase::StartPreChase()
{
	ACIGameStateBase* CIGameState = GetCIGameState(); // 게임 스테이트 가져오기
	if (!CIGameState) // 안돼있으면 리턴
	{
		return;
	}

	CIGameState->SetPhase(ECIMatchPhase::PreChase, PreChaseDuration); // 추격 직전 대기 시작

	EndPoliceSpectate(); // 경찰 관전 종료, 검은 화면

	GetWorldTimerManager().SetTimer(PhaseTimerHandle, this, &ACIGameModeBase::StartChasing, static_cast<float>(PreChaseDuration), false); // 대기 시간이 끝나면 StartChasing 호출
}

void ACIGameModeBase::StartChasing()
{
	ACIGameStateBase* CIGameState = GetCIGameState(); // 게임 스테이트 가져오기
	if (!CIGameState) // 안돼있으면 리턴
	{
		return;
	}

	CIGameState->SetPhase(ECIMatchPhase::Chasing, ChasingDuration); // 추격 시작

	DeployPolice(); // 경찰 투입

	GetWorldTimerManager().SetTimer(PhaseTimerHandle, this, &ACIGameModeBase::OnChaseTimeOver, static_cast<float>(ChasingDuration), false); // 추격 시간이 끝나면 OnChaseTimeOver 호출
}

APawn* ACIGameModeBase::FindThiefPawn() const // 관전할 도둑 찾기
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		const ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Thief && PlayerController->GetPawn()) // 역할이 도둑이고 캐릭터가 있으면
		{
			return PlayerController->GetPawn();
		}
	}

	return nullptr; // 도둑 못찾음
}

void ACIGameModeBase::ParkPolice(APlayerController* Player)
{
    const ACIPlayerState* State = Player ? Player->GetPlayerState<ACIPlayerState>() : nullptr;
    APawn* Pawn = Player ? Player->GetPawn() : nullptr;
    if (!State || State->PlayerRole != ECIPlayerRole::Police || !Pawn) return;
    TArray<AActor*> WaitingPoints;
    UGameplayStatics::GetAllActorsWithTag(GetWorld(), TEXT("PoliceWaiting"), WaitingPoints);
    // 대기실이 없는 테스트 맵의 기존 동작은 유지함
    if (WaitingPoints.IsEmpty()) return;
    if (!Pawn->TeleportTo(WaitingPoints[0]->GetActorLocation(), WaitingPoints[0]->GetActorRotation()))
    {
        UE_LOG(LogTemp, Warning, TEXT("[Deploy] Police waiting teleport failed"));
        return;
    }
    // 시점만 바꾸면 경찰 몸은 맵에 남으므로 실제 위치와 표시도 함께 처리함
    Pawn->SetActorHiddenInGame(true);
    Pawn->SetActorEnableCollision(false);
    if (ACharacter* Character = Cast<ACharacter>(Pawn))
    {
        Character->GetCharacterMovement()->StopMovementImmediately();
        Character->GetCharacterMovement()->DisableMovement();
    }
    Pawn->ForceNetUpdate();
}

void ACIGameModeBase::BeginPoliceSpectate() // 숨는 시간동안 경찰을 도둑시점으로
{
	APawn* ThiefPawn = FindThiefPawn();
	if (!ThiefPawn)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Spectate] 관전할 도둑 캐릭터를 찾지 못함"));
		return;
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		const ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Police) // 경찰이면
		{
			ParkPolice(PlayerController);
            // 원격 경찰 클라이언트에도 관전 대상을 직접 전달함
            PlayerController->SetViewTarget(ThiefPawn);
            PlayerController->ClientSetViewTarget(ThiefPawn);
		}
	}
}

void ACIGameModeBase::EndPoliceSpectate() // 숨는 시간 이후 5초간 화면을 검게 만듦
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		const ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Police) // 경찰이면
		{
			// 먼저 화면을 검게 덮고 (투명도 1, 즉시, 끝난 뒤에도 유지)
			PlayerController->ClientSetCameraFade(true, FColor::Black, FVector2D(1.f, 1.f), 0.f, false, true);

			// 그다음 시점을 자기 캐릭터로 되돌림 (대기실이 비쳐 보이지 않게 화면을 먼저 덮음)
			PlayerController->SetViewTarget(PlayerController->GetPawn());
            PlayerController->ClientSetViewTarget(PlayerController->GetPawn());
		}
	}
}

void ACIGameModeBase::DeployPolice() // 경찰 투입 후 화면 다시 보이도록 설정, 투입 위치 랜덤으로 하는것도 가능
{
	TArray<AActor*> DeployPoints;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), PoliceDeployTag, DeployPoints); // 투입 위치 찾기

	if (DeployPoints.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Deploy] '%s' 태그가 붙은 투입 위치가 없음"), *PoliceDeployTag.ToString());
	}

	int32 DeployIndex = 0;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		const ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		if (!CIPlayerState || CIPlayerState->PlayerRole != ECIPlayerRole::Police) // 경찰이 아니면 건너뜀
		{
			continue;
		}

		APawn* PolicePawn = PlayerController->GetPawn();
		if (PolicePawn && DeployPoints.Num() > 0)
		{
			// 경찰이 여러 명이면 투입 위치를 돌아가며 사용
			AActor* DeployPoint = DeployPoints[DeployIndex % DeployPoints.Num()];
			// 충돌 가능한 위치로 투입된 뒤에만 몸과 이동을 다시 켬
            PolicePawn->SetActorEnableCollision(true);
            if (!PolicePawn->TeleportTo(DeployPoint->GetActorLocation(), DeployPoint->GetActorRotation()))
            {
                PolicePawn->SetActorEnableCollision(false);
                UE_LOG(LogTemp, Warning, TEXT("[Deploy] Police deployment blocked"));
                continue;
            }
            PolicePawn->SetActorHiddenInGame(false);
            if (ACharacter* Character = Cast<ACharacter>(PolicePawn))
                Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            PolicePawn->ForceNetUpdate();
            PlayerController->SetViewTarget(PolicePawn);
            PlayerController->ClientSetViewTarget(PolicePawn);
			++DeployIndex;
		}

		PlayerController->ClientSetCameraFade(false); // 검은 화면 해제
	}
}

void ACIGameModeBase::ReportArrest()
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Chasing) // 추격 중이 아니면 리턴
	{
		return;
	}

	EndMatch(ECIPlayerRole::Police, ECIMatchEndReason::Arrested); // 경찰 승
}

void ACIGameModeBase::ReportEscape()
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Chasing) // 추격 중이 아니면 리턴
	{
		return;
	}

	if (!CIGameState->HasEnoughKeys()) // 열쇠가 부족하면 탈출 불가
	{
		return;
	}

	EndMatch(ECIPlayerRole::Thief, ECIMatchEndReason::Escaped); // 도둑 승
}

void ACIGameModeBase::ReportKeyCollected()
{
	ACIGameStateBase* CIGameState = GetCIGameState();

	// [디버그] 열쇠 획득 요청이 GameMode까지 전달되는지 확인
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[TeamKeys][GM] Called / Phase=%d / GameState=%s"),
		CIGameState ? static_cast<int32>(CIGameState->Phase) : -1,
		*GetNameSafe(CIGameState)
	);

	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Chasing) // 추격 중이 아니면 리턴
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[TeamKeys][GM] Key collection skipped")
		);

		return;
	}

	CIGameState->AddCollectedKey(); // 열쇠 1개 추가

	// [디버그] 실제 팀 전체 열쇠 개수 확인
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[TeamKeys][GM] CollectedKeys=%d / RequiredKeys=%d"),
		CIGameState->CollectedKeys,
		CIGameState->RequiredKeys
	);
}

void ACIGameModeBase::ReportForfeit(APlayerController* Player)
{
	const ACIGameStateBase* State = GetCIGameState();
	const ACIPlayerState* PlayerState = Player ? Player->GetPlayerState<ACIPlayerState>() : nullptr;
	if (!State || !PlayerState || 
		(State->Phase != ECIMatchPhase::Hiding && 
		 State->Phase != ECIMatchPhase::PreChase &&
		 State->Phase != ECIMatchPhase::Chasing))
	{
		return;
	}

	// 요청한 쪽의 반대 역할을 승자로 기록함
	const ECIPlayerRole ForfeitingRole = PlayerState->PlayerRole;
	if (ForfeitingRole == ECIPlayerRole::Police || ForfeitingRole == ECIPlayerRole::Thief)
	{
		EndMatch(ForfeitingRole == ECIPlayerRole::Police ? ECIPlayerRole::Thief : ECIPlayerRole::Police,
			ECIMatchEndReason::Forfeited);
	}
}

void ACIGameModeBase::OnChaseTimeOver()
{
	EndMatch(ECIPlayerRole::Police, ECIMatchEndReason::TimeOver); // 시간 종료. 경찰 승
}

void ACIGameModeBase::Logout(AController* Exiting)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	const bool bInMatch = CIGameState && 
		(bOpeningInProgress || CIGameState->Phase == ECIMatchPhase::Hiding ||
	     CIGameState->Phase == ECIMatchPhase::PreChase || 
		 CIGameState->Phase == ECIMatchPhase::Chasing); // 지금 게임이 진행중인지.

	if (bInMatch && Exiting)
	{
		if (ACIPlayerState* ExitingPlayerState = Exiting->GetPlayerState<ACIPlayerState>())
		{
			ECIPlayerRole WinnerRole = ECIPlayerRole::None;
			// 나간 사람의 반대 역할이 승리
			if (ExitingPlayerState->PlayerRole == ECIPlayerRole::Police)
			{
				WinnerRole = ECIPlayerRole::Thief;
			}
			else if (ExitingPlayerState->PlayerRole == ECIPlayerRole::Thief)
			{
				WinnerRole = ECIPlayerRole::Police;
			}

			if (WinnerRole != ECIPlayerRole::None) // 역할이 정해진 사람이 나갔을 때만 판정
			{
				EndMatch(WinnerRole, ECIMatchEndReason::Disconnected);
			}
		}
	}

    // 게임 종료한 플레이어를 목록에서 제거.
    if (UCIGameInstance* MatchInstance = GetGameInstance<UCIGameInstance>())
    {
        if (APlayerState* State = Exiting ? Exiting->GetPlayerState<APlayerState>() : nullptr)
        {
            MatchInstance->RemoveMatchParticipant(State->GetPlayerId());
        }
    }

    Super::Logout(Exiting);
    // 대기 중인 참가자의 진입 완료 여부를 다시 확인.
    TryStartHiding();
}

void ACIGameModeBase::EndMatch(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase == ECIMatchPhase::MatchEnd) // 이미 끝났으면 리턴
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(PhaseTimerHandle); // 남은 단계 타이머 취소

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PlayerController = It->Get())
		{
			PlayerController->ClientSetCameraFade(false);
			PlayerController->SetViewTargetWithBlend(PlayerController->GetPawn(), 0.f);
		}
	}

	CIGameState->SetMatchResult(InWinnerRole, InEndReason); // 결과 기록
	CIGameState->SetPhase(ECIMatchPhase::MatchEnd, 0.0); // 다음 단계로 설정
    if (bOpeningInProgress) FinishOpening(); // 중도 퇴장 시에도 카메라와 입력을 돌려놓음
    // 종료 사유에 맞는 결과 장면만 재생함
    if (InEndReason == ECIMatchEndReason::FoundInHiding) BeginOpening(true);
    else if (InEndReason == ECIMatchEndReason::Escaped) BeginOpening(false, true);
    else if (InEndReason == ECIMatchEndReason::Arrested || InEndReason == ECIMatchEndReason::TimeOver)
        BeginOpening(false, false, true);
}

void ACIGameModeBase::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

#if WITH_EDITOR
	// PIE에서 직접 켠 경우에만 HUD 테스트용 역할을 배정함
	if (GetWorld()->WorldType != EWorldType::PIE ||
		CVarCIHUDPreview.GetValueOnGameThread() == 0 ||
		(!GetWorld()->GetMapName().EndsWith(TEXT("L_Museum_FinalBase_P01")) &&
		 !GetWorld()->GetMapName().EndsWith(TEXT("L_CatchIt_HideAndChase_P01"))))
	{
		return;
	}

	ACIGameStateBase* MatchState = GetGameState<ACIGameStateBase>();
	if (!MatchState || MatchState->Phase != ECIMatchPhase::WaitingForPlayers ||
		MatchState->PlayerArray.Num() != 2)
	{
		return;
	}

	ACIPlayerState* Police = Cast<ACIPlayerState>(MatchState->PlayerArray[0]);
	ACIPlayerState* Thief = Cast<ACIPlayerState>(MatchState->PlayerArray[1]);
	if (Police && Thief)
	{
		Police->SetPlayerRole(ECIPlayerRole::Police);
		Thief->SetPlayerRole(ECIPlayerRole::Thief);
		MatchState->SetPhase(ECIMatchPhase::Chasing, 180.0);
	}
#endif
}

void ACIGameModeBase::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    // 기본 폰 생성과 Seamless Travel의 플레이어 초기화를 먼저 진행.
    Super::HandleStartingNewPlayer_Implementation(NewPlayer);

    // 캐릭터의 기존 체력 이벤트를 구독함. 공격과 피해량은 여기서 바꾸지 않음
    if (ACatch_ItCharacter* Character = NewPlayer ? Cast<ACatch_ItCharacter>(NewPlayer->GetPawn()) : nullptr)
        Character->OnHealthChanged.AddUniqueDynamic(this, &ThisClass::HandleThiefHealthChanged);

    // 로비에서 넘어온 경찰은 오프닝 이전부터 맵 밖에 대기시킴
    ParkPolice(NewPlayer);

    UCIGameInstance* MatchInstance = GetGameInstance<UCIGameInstance>();
    ACIGameStateBase* MatchState = GetCIGameState();
    ACIPlayerState* State = NewPlayer ? NewPlayer->GetPlayerState<ACIPlayerState>() : nullptr;

	// GameInstance, GameState, PlayerState가 유효한지 확인.
	// 이미 플레이어가 접속 요청 플레이어 목록에 있는지 확인.
	if (!MatchInstance || !MatchState || !State || !MatchInstance->IsExpectedMatchPlayer(State->GetPlayerId()))
	{
		return;
	}

    if (ACatch_ItPlayerController* Controller = Cast<ACatch_ItPlayerController>(NewPlayer))
    {
		// 본 게임에 접속 확인을 요청.
        Controller->ClientBeginMatchEntryCheck();
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("[MatchEntry] Unsupported controller class: %s"),
            *GetNameSafe(NewPlayer->GetClass()));
    }
}

bool ACIGameModeBase::NotifyPlayerEnteredMatch(APlayerController* Player)
{
    UCIGameInstance* MatchInstance = GetGameInstance<UCIGameInstance>();
    ACIGameStateBase* MatchState = GetCIGameState();
    ACIPlayerState* State = Player ? Player->GetPlayerState<ACIPlayerState>() : nullptr;
	// Instance, State, CIPlayerState가 유효한지 확인.
	// 관전 플레이어 인지, 이미 접속 요청이 되어있는 플레이어인지 확인.
	// 레벨에 로딩이 되어 있고 플레이어 Pawn이 유효한지 확인.
	// 플레이어에 역할이 정상적으로 배정 되어있는지 확인.
    if (!ACIFurnitureLayoutManager::IsPlayerReady(Player) ||
        !MatchInstance || !MatchState || !IsValid(State) || State->IsInactive() ||
        !MatchInstance->IsExpectedMatchPlayer(State->GetPlayerId()) ||
        !Player->HasClientLoadedCurrentWorld() || !IsValid(Player->GetPawn()) ||
        (State->PlayerRole != ECIPlayerRole::Police && State->PlayerRole != ECIPlayerRole::Thief))
    {
        return false;
    }

    // 이미 접속 완료 플레이어 목록에 있는 플레이어 True 반환.
	if (MatchInstance->HasPlayerEnteredMatch(State->GetPlayerId()))
	{
		return true;
	}
	// 현재 게임 진행 상태가 도둑 준비 시간이 아닐 때, False 반환.
	if (MatchState->Phase != ECIMatchPhase::WaitingForPlayers)
	{
		return false;
	}
	// 접속 완료 된 플레이어를 접속 완료 플레이어 목록에 추가.
    MatchInstance->MarkPlayerEnteredMatch(State->GetPlayerId());

    UE_LOG(LogTemp, Display, TEXT("[MatchEntry] Entered %d/%d: %s (PlayerId=%d)"),
        MatchInstance->GetEnteredMatchPlayerCount(), MatchInstance->GetExpectedMatchPlayerCount(),
        *State->GetPlayerName(), State->GetPlayerId());

	// 다음 게임 진행 상태로 변경 가능한지 확인.
    TryStartHiding();
    return true;
}

void ACIGameModeBase::TryStartHiding()
{
    UCIGameInstance* MatchInstance = GetGameInstance<UCIGameInstance>();
    ACIGameStateBase* MatchState = GetCIGameState();
	// GameInstance, GameState가 유효한지 확인.
	// 게임 진행 상황이 도둑 준비 시간인지 확인.
	// 모든 플레이어가 접속을 완료하였는지 확인.
	if (!MatchInstance || !MatchState || MatchState->Phase != ECIMatchPhase::WaitingForPlayers ||
		!MatchInstance->HaveAllPlayersEnteredMatch())
	{
		return;
	}

    // 숨기 시간의 기준은 서버. 기존 HUD는 복제된 종료 시각으로 남은 시간을 표시.
    // 숨기 단계와 추격 전환 타이머를 같이 시작함
    StartHiding();

    MatchState->ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("[MatchEntry] All %d participants entered. Hiding started for %.1f seconds."),
        MatchInstance->GetExpectedMatchPlayerCount(), HidingDuration);
}
// GameMode는 서버에만 있으므로 참가자 확정과 전체 시작 순서는 여기서 결정함
void ACIGameModeBase::BeginOpening(bool bForHidingCapture, bool bForEscape, bool bForCapture)
{
    bCaptureSequence = bForCapture;
    bEscapeSequence = bForEscape;
    bHidingCaptureSequence = bForHidingCapture;
    bOpeningInProgress = true;
    OpeningParticipants.Reset();
    OpeningReadyPlayers.Reset();
    // 준비 완료를 보낸 실제 경기 참가자에게만 컷신을 보냄
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        ACatch_ItPlayerController* PC = Cast<ACatch_ItPlayerController>(It->Get());
        const ACIPlayerState* State = PC ? PC->GetPlayerState<ACIPlayerState>() : nullptr;
        if (!PC || !State || (State->PlayerRole != ECIPlayerRole::Police && State->PlayerRole != ECIPlayerRole::Thief)) continue;
        OpeningParticipants.Add(PC);
        if (ACharacter* Character = Cast<ACharacter>(PC->GetPawn()))
        {
            UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
            // 클라이언트 입력 차단과 별개로 서버에서도 실제 캐릭터 이동을 멈춤
            OpeningMovementModes.Add(Character, FIntPoint(Movement->MovementMode, Movement->CustomMovementMode));
            Movement->StopMovementImmediately();
            Movement->DisableMovement();
        }
    }
    // 로딩 실패나 응답 누락이 있어도 검은 화면에서 계속 기다리지 않음
    GetWorldTimerManager().SetTimer(OpeningTimer, this, &ThisClass::FinishOpening, 20.f, false);
    if (OpeningParticipants.IsEmpty()) { FinishOpening(); return; }
    for (const auto& WeakPC : OpeningParticipants)
        if (ACatch_ItPlayerController* PC = WeakPC.Get())
        {
            if (bCaptureSequence) PC->ClientPrepareCapture(GetCIGameState()->EndReason == ECIMatchEndReason::TimeOver);
            else if (bEscapeSequence) PC->ClientPrepareEscape();
            else if (bHidingCaptureSequence) PC->ClientPrepareHidingCapture();
            else PC->ClientPrepareOpening();
        }
    UE_LOG(LogTemp, Display, TEXT("[Opening] Waiting for %d local stages"), OpeningParticipants.Num());
}

void ACIGameModeBase::NotifyOpeningReady(ACatch_ItPlayerController* Player, bool bSuccess)
{
    // 이전 컷신의 늦은 응답, 참가자가 아닌 요청, 중복 완료 응답은 무시함
    if (!bOpeningInProgress || !OpeningParticipants.Contains(Player) || OpeningReadyPlayers.Contains(Player)) return;
    if (!bSuccess)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Opening] Stage load failed; continuing safely without the opening"));
        FinishOpening();
        return;
    }
    OpeningReadyPlayers.Add(Player);
    // 한쪽만 먼저 로딩됐다고 재생하지 않고 이번 참가자 전원의 응답을 기다림
    if (OpeningReadyPlayers.Num() != OpeningParticipants.Num()) return;
    // 서버 시각으로 재생 시점을 맞춤. 7초는 기존 준비 시간 30초에 포함하지 않음
    // RPC가 각 화면에 도착할 여유로 0.5초를 둠
    const double StartAt = GetWorld()->GetGameState()->GetServerWorldTimeSeconds() + .5;
    for (const auto& WeakPC : OpeningParticipants)
        if (ACatch_ItPlayerController* PC = WeakPC.Get()) PC->ClientPlayOpening(StartAt);
    // 오프닝 7초, 은신 발각과 일반 체포 4초, 탈출 5초임. 시작 여유 0.5초를 더함
    const float SequenceDuration = bEscapeSequence ? 5.f : ((bHidingCaptureSequence || bCaptureSequence) ? 4.f : 7.f);
    GetWorldTimerManager().SetTimer(OpeningTimer, this, &ThisClass::FinishOpening, SequenceDuration + .5f, false);
    UE_LOG(LogTemp, Display, TEXT("[Opening] All stages ready; duration=%.1f starts at %.3f"), SequenceDuration, StartAt);
}

void ACIGameModeBase::FinishOpening()
{
    if (!bOpeningInProgress) return;
    const bool bWasResultSequence = bHidingCaptureSequence || bEscapeSequence || bCaptureSequence;
    bCaptureSequence = false;
    bEscapeSequence = false;
    bHidingCaptureSequence = false;
    bOpeningInProgress = false;
    // 먼저 완료로 기록해야 아래 StartHiding에서 컷신으로 다시 들어가지 않음
    bOpeningCompleted = true;
    GetWorldTimerManager().ClearTimer(OpeningTimer);
    for (const auto& WeakPC : OpeningParticipants)
        if (ACatch_ItPlayerController* PC = WeakPC.Get()) PC->ClientFinishOpening();
    for (const auto& Pair : OpeningMovementModes)
    {
        if (ACharacter* Character = Cast<ACharacter>(Pair.Key.Get()))
            Character->GetCharacterMovement()->SetMovementMode(static_cast<EMovementMode>(Pair.Value.X), static_cast<uint8>(Pair.Value.Y));
    }
    OpeningMovementModes.Reset();
    OpeningReadyPlayers.Reset();
    OpeningParticipants.Reset();
    UE_LOG(LogTemp, Display, TEXT("[Opening] Finished; result sequence=%s"), bWasResultSequence ? TEXT("true") : TEXT("false"));
    // 중도 퇴장으로 이미 MatchEnd가 됐다면 StartHiding의 단계 검사에서 걸러짐
    if (!bWasResultSequence) StartHiding();
}

void ACIGameModeBase::ReportHidingArrest()
{
    const ACIGameStateBase* State = GetCIGameState();
    // 승패는 먼저 서버에서 확정함. 컷신은 확정된 결과를 보여주는 용도임
    if (!State || State->Phase != ECIMatchPhase::Chasing) return;
    EndMatch(ECIPlayerRole::Police, ECIMatchEndReason::FoundInHiding);
}

void ACIGameModeBase::HandleThiefHealthChanged(int32 NewHealth, int32 MaxHealth)
{
    const ACIGameStateBase* State = GetCIGameState();
    // 서버의 체력이 0이 됐을 때만 확인함. 첫 피격이나 이미 끝난 경기는 제외함
    if (NewHealth > 0 || !State || State->Phase != ECIMatchPhase::Chasing) return;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        const ACIPlayerState* PS = PC ? PC->GetPlayerState<ACIPlayerState>() : nullptr;
        const ACatch_ItCharacter* Character = PC ? Cast<ACatch_ItCharacter>(PC->GetPawn()) : nullptr;
        if (PS && PS->PlayerRole == ECIPlayerRole::Thief && Character && Character->IsOutOfHealth())
        {
            // 기본 체력이 2이므로 두 번째 정상 피격에서 기존 체포 판정으로 이어짐
            ReportArrest();
            return;
        }
    }
}
