#include "GameMode/CIGameModeBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "UI/CIMatchHUD.h"
#include "UI/CIFurnitureLayoutManager.h"
#include "Engine/World.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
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

void ACIGameModeBase::PreLogin(const FString& Options, const FString& Address,
    const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);

    // 로딩 대기와 경기 종료를 포함해 본 게임 맵에서는 새로운 접속을 받지 않는다.
    if (ErrorMessage.IsEmpty())
    {
        ErrorMessage = TEXT("MatchJoinClosed");
        UE_LOG(LogTemp, Display, TEXT("[MatchEntry] Connection rejected: match admission is closed."));
    }
}

APlayerController* ACIGameModeBase::Login(UPlayer* NewPlayer, ENetRole InRemoteRole,
    const FString& Portal, const FString& Options,
    const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    // 로비에서 PreLogin을 통과한 직후 맵이 바뀐 접속도 컨트롤러 생성 전에 차단한다.
    // 기존 참가자의 Seamless Travel은 Login을 거치지 않는다.
    if (Cast<UNetConnection>(NewPlayer))
    {
        ErrorMessage = TEXT("MatchJoinClosed");
        UE_LOG(LogTemp, Display, TEXT("[MatchEntry] Login rejected: match admission is closed."));
        return nullptr;
    }

    // 에디터나 Standalone에서 직접 실행하는 로컬 플레이어 생성은 유지한다.
    return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
}

ACIGameStateBase* ACIGameModeBase::GetCIGameState() const
{
	return GetGameState<ACIGameStateBase>(); // CIGameState로 캐스팅해서 반환. 실패 시 nullptr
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
	// 화면 타이머는 숨는 시간 + 대기 시간을 합쳐서 표시 (30초가 이어서 흐름)
	CIGameState->SetPhase(ECIMatchPhase::Hiding, HidingDuration + PreChaseDuration);

	InitThiefList(); // 도둑 목록 초기화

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

void ACIGameModeBase::InitThiefList()
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState)
	{
		return;
	}

	TArray<APlayerState*> Thieves;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Thief &&
			!RemovedPlayers.Contains(CIPlayerState)) // 도둑이고 빠지지 않았으면 목록에 추가
		{
			Thieves.Add(CIPlayerState);
		}
	}

	CIGameState->InitThiefStates(Thieves); // GameState에 넘겨서 전원 활동 중으로 등록

	UE_LOG(LogTemp, Display, TEXT("[Thief] 도둑 목록 초기화: %d명"), Thieves.Num());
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
	SpectateIndices.Reset(); // 새 숨는 시간이 시작되면 모두 첫 번째 도둑부터 봄

	if (GetActiveThiefPawns().Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Spectate] 관전할 도둑 캐릭터를 찾지 못함"));
		return;
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Police && !RemovedPlayers.Contains(CIPlayerState)) // 경기 중인 경찰이면
		{
			ParkPolice(PlayerController);
			// 원격 경찰 클라이언트에도 관전 대상을 직접 전달함
			ApplySpectateView(PlayerController, GetSpectateTargetFor(PlayerController));
		}
	}

	ScheduleSpectateRefresh(); // 대기실 이동 직후 시점이 덮어써지는 경우를 대비해 한 번 더 지정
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

void ACIGameModeBase::ReportArrest(APlayerState* ArrestedThief)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Chasing) // 추격 중이 아니면 리턴
	{
		return;
	}

	if (!CIGameState->SetThiefStatus(ArrestedThief, ECIThiefStatus::Arrested)) // 활동 중인 도둑이 아니면 무시
	{
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[Thief] 체포: %s"), *GetNameSafe(ArrestedThief));

	CheckAllThievesArrested(); // 전원 체포됐는지 확인

	if (CIGameState->Phase != ECIMatchPhase::MatchEnd) // 경기가 계속되면 잡힌 도둑 제거
	{
		RemoveArrestedThief(ArrestedThief);
	}
}

void ACIGameModeBase::ReportEscape(APlayerState* EscapedThief)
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

	if (!CIGameState->SetThiefStatus(EscapedThief, ECIThiefStatus::Escaped)) // 활동 중인 도둑이 아니면 무시
	{
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[Thief] 탈출: %s"), *GetNameSafe(EscapedThief));

	EndMatch(ECIPlayerRole::Thief, ECIMatchEndReason::Escaped); // 한 명이라도 탈출하면 도둑 승
}

void ACIGameModeBase::CheckAllThievesArrested(ECIMatchEndReason InEndReason)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState)
	{
		return;
	}

	const int32 ActiveCount = CIGameState->GetThiefCountByStatus(ECIThiefStatus::Active);
	const int32 ArrestedCount = CIGameState->GetThiefCountByStatus(ECIThiefStatus::Arrested);

	if (ActiveCount == 0 && ArrestedCount > 0) // 활동 중인 도둑이 없고, 체포된 도둑이 있으면
	{
		EndMatch(ECIPlayerRole::Police, InEndReason); // 경찰 승 (마지막 체포 방식에 맞는 종료 이유)
	}
}

void ACIGameModeBase::RemoveArrestedThief(APlayerState* ArrestedThief)
{
	APlayerController* PlayerController = ArrestedThief ? ArrestedThief->GetPlayerController() : nullptr;
	if (!PlayerController)
	{
		return;
	}

	if (APawn* ThiefPawn = PlayerController->GetPawn())
	{
		PlayerController->UnPossess(); // 조종만 끊음. 캐릭터는 시체로 맵에 남김 (시체 연출은 캐릭터 쪽 코드가 처리)

		if (ACharacter* Character = Cast<ACharacter>(ThiefPawn))
		{
			Character->GetCharacterMovement()->StopMovementImmediately(); // 미끄러지지 않게 정지
			Character->GetCharacterMovement()->DisableMovement();         // 이후 이동 불가
		}
	}

	RefreshThiefSpectators(); // 이 도둑을 포함한 캐릭터 없는 도둑들의 관전 대상 갱신

	// 조종을 끊으면 엔진이 시점을 컨트롤러로 되돌리는데, 그게 늦게 도착하면 관전 지정이 덮어써져 까만 화면이 됨
	// 잠시 뒤 한 번 더 지정해서 관전 대상이 마지막에 적용되게 함
	ScheduleSpectateRefresh();
}

APawn* ACIGameModeBase::FindActiveThiefPawn() const
{
	const ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState)
	{
		return nullptr;
	}

	for (const FCIThiefState& State : CIGameState->ThiefStates)
	{
		if (State.Status == ECIThiefStatus::Active && State.PlayerState) // 활동 중인 도둑이면
		{
			if (APawn* ThiefPawn = State.PlayerState->GetPawn())
			{
				return ThiefPawn;
			}
		}
	}

	return nullptr;
}

void ACIGameModeBase::RefreshThiefSpectators()
{
	if (!IsMatchInProgress()) // 경기가 끝났으면 결과 화면 처리에 맡김
	{
		return;
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		// 조종 중인 캐릭터가 없는 도둑 = 체포됐거나 포기한 도둑 → 살아 있는 도둑을 관전
		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Thief && !PlayerController->GetPawn())
		{
			ApplySpectateView(PlayerController, GetSpectateTargetFor(PlayerController));
		}
	}
}

TArray<APawn*> ACIGameModeBase::GetActiveThiefPawns() const
{
	TArray<APawn*> Result;

	const ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState)
	{
		return Result;
	}

	for (const FCIThiefState& State : CIGameState->ThiefStates)
	{
		if (State.Status == ECIThiefStatus::Active && State.PlayerState) // 활동 중인 도둑이면
		{
			if (APawn* ThiefPawn = State.PlayerState->GetPawn())
			{
				Result.Add(ThiefPawn);
			}
		}
	}

	return Result;
}

APawn* ACIGameModeBase::GetSpectateTargetFor(APlayerController* Spectator)
{
	TArray<APawn*> Targets = GetActiveThiefPawns();
	if (!Spectator || Targets.Num() == 0)
	{
		return nullptr;
	}

	// 이 관전자가 고른 번호를 유지. 도둑 수가 줄어 범위를 벗어나면 마지막 도둑으로 맞춤
	int32& Index = SpectateIndices.FindOrAdd(Spectator);
	Index = FMath::Clamp(Index, 0, Targets.Num() - 1);

	return Targets[Index];
}

void ACIGameModeBase::ApplySpectateView(APlayerController* Spectator, APawn* Target)
{
	if (!Spectator || !Target)
	{
		return;
	}

	// 거리와 상관없이 관전 대상이 모든 클라이언트에 복제되도록 함 (없으면 클라이언트에서 대상이 없어 까만 화면)
	Target->bAlwaysRelevant = true;
	Target->ForceNetUpdate();

	// 서버와 해당 클라이언트 양쪽에 관전 대상을 전달 (팀원 코드와 같은 방식)
    // 개인 컷신 중에는 관전 갱신 RPC가 컷신 카메라를 덮어쓰지 않게 함
    if (const ACatch_ItPlayerController* PC = Cast<ACatch_ItPlayerController>(Spectator);
        PC && PC->IsPersonalHidingCaptureActive()) return;
	Spectator->SetViewTarget(Target);
	Spectator->ClientSetViewTarget(Target);
}

void ACIGameModeBase::RefreshAllSpectators()
{
	RefreshPoliceSpectate();
	RefreshThiefSpectators();
}

void ACIGameModeBase::ScheduleSpectateRefresh()
{
	// 같은 핸들을 쓰므로 짧은 시간에 여러 번 불려도 마지막 한 번만 실행됨
	GetWorldTimerManager().SetTimer(SpectateRefreshTimer, this, &ACIGameModeBase::RefreshAllSpectators, 0.3f, false);
}

void ACIGameModeBase::CycleSpectateTarget(APlayerController* Spectator, int32 Direction)
{
	const ACIGameStateBase* CIGameState = GetCIGameState();
	ACIPlayerState* SpectatorState = Spectator ? Spectator->GetPlayerState<ACIPlayerState>() : nullptr;
	if (!CIGameState || !SpectatorState || Direction == 0)
	{
		return;
	}

	// 관전 중인 사람만 바꿀 수 있음
	const bool bPoliceSpectating = SpectatorState->PlayerRole == ECIPlayerRole::Police &&
		CIGameState->Phase == ECIMatchPhase::Hiding && !RemovedPlayers.Contains(SpectatorState);
	const bool bThiefSpectating = SpectatorState->PlayerRole == ECIPlayerRole::Thief &&
		IsMatchInProgress() && !Spectator->GetPawn(); // 조종 중인 캐릭터가 없음 = 체포 또는 포기
	if (!bPoliceSpectating && !bThiefSpectating)
	{
		return;
	}

	TArray<APawn*> Targets = GetActiveThiefPawns();
	if (Targets.Num() == 0)
	{
		return;
	}

	// 현재 번호에서 Direction만큼 이동, 끝에 닿으면 반대쪽으로 순환 (음수 나머지 방지)
	int32& Index = SpectateIndices.FindOrAdd(Spectator);
	Index = ((Index + Direction) % Targets.Num() + Targets.Num()) % Targets.Num();

	ApplySpectateView(Spectator, Targets[Index]);

	UE_LOG(LogTemp, Display, TEXT("[Spectate] %s → %d/%d번 도둑 관전"),
		*GetNameSafe(SpectatorState), Index + 1, Targets.Num());
}

bool ACIGameModeBase::IsMatchInProgress() const
{
	const ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState)
	{
		return false;
	}

	return CIGameState->Phase == ECIMatchPhase::Hiding ||
		CIGameState->Phase == ECIMatchPhase::PreChase ||
		CIGameState->Phase == ECIMatchPhase::Chasing ||
		(bOpeningInProgress && CIGameState->Phase == ECIMatchPhase::WaitingForPlayers); // 시작 컷신 중
}

void ACIGameModeBase::HandlePlayerLeave(AController* Leaving, ECIMatchEndReason InEndReason, bool bDestroyPawn)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	ACIPlayerState* LeavingState = Leaving ? Leaving->GetPlayerState<ACIPlayerState>() : nullptr;
	if (!CIGameState || !LeavingState || !IsMatchInProgress()) // 경기 중이 아니면 무시
	{
		return;
	}

	const ECIPlayerRole LeavingRole = LeavingState->PlayerRole;
	if (LeavingRole != ECIPlayerRole::Police && LeavingRole != ECIPlayerRole::Thief) // 역할이 없으면 무시
	{
		return;
	}

	if (RemovedPlayers.Contains(LeavingState)) // 이미 빠진 사람 (포기 후 나감 등)
	{
		return;
	}

	RemovedPlayers.Add(LeavingState);

	if (LeavingRole == ECIPlayerRole::Thief)
	{
		CIGameState->RemoveThief(LeavingState); // 도둑 목록에서 제거
	}

	if (bDestroyPawn) // 포기: 캐릭터를 직접 제거 (나감은 엔진이 제거함)
	{
		if (APawn* LeavingPawn = Leaving->GetPawn())
		{
			Leaving->UnPossess();
			LeavingPawn->Destroy();
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[Leave] %s 빠짐 (Role=%d, Reason=%d)"),
		*GetNameSafe(LeavingState), static_cast<int32>(LeavingRole), static_cast<int32>(InEndReason));

	// 그 역할이 0명이 되면 그 역할 패배
	if (CountRemainingRoleMembers(LeavingRole, Leaving) == 0)
	{
		EndMatch(LeavingRole == ECIPlayerRole::Police ? ECIPlayerRole::Thief : ECIPlayerRole::Police, InEndReason);
		return;
	}

	// 도둑이 빠졌으면, 남은 도둑이 전부 체포 상태인지 확인
	if (LeavingRole == ECIPlayerRole::Thief)
	{
		CheckAllThievesArrested();
		if (CIGameState->Phase == ECIMatchPhase::MatchEnd)
		{
			return;
		}
	}

	// 경기가 계속되면 관전 대상 갱신 (빠진 도둑을 보고 있던 사람들, 포기한 도둑 본인 포함)
	RefreshThiefSpectators();
	RefreshPoliceSpectate();

	// 포기한 경찰은 남은 경찰을 관전 (포기한 도둑은 위의 RefreshThiefSpectators에서 처리됨)
	if (bDestroyPawn && LeavingRole == ECIPlayerRole::Police)
	{
		ApplySpectateView(Cast<APlayerController>(Leaving), FindRemainingPolicePawn(Leaving));
	}

	ScheduleSpectateRefresh(); // 조종 해제로 시점이 덮어써지는 경우를 대비해 한 번 더 지정
}

int32 ACIGameModeBase::CountRemainingRoleMembers(ECIPlayerRole TargetRole, const AController* Exclude) const
{
	int32 Count = 0;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		if (!PlayerController || PlayerController == Exclude) // 지금 빠지는 사람은 제외
		{
			continue;
		}

		ACIPlayerState* CIPlayerState = PlayerController->GetPlayerState<ACIPlayerState>();
		if (CIPlayerState && CIPlayerState->PlayerRole == TargetRole && !RemovedPlayers.Contains(CIPlayerState)) // 같은 역할이고 아직 경기에 남아 있으면
		{
			++Count;
		}
	}

	return Count;
}

APawn* ACIGameModeBase::FindRemainingPolicePawn(const AController* Exclude) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		if (!PlayerController || PlayerController == Exclude)
		{
			continue;
		}

		ACIPlayerState* CIPlayerState = PlayerController->GetPlayerState<ACIPlayerState>();
		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Police &&
			!RemovedPlayers.Contains(CIPlayerState) && PlayerController->GetPawn())
		{
			return PlayerController->GetPawn();
		}
	}

	return nullptr;
}

void ACIGameModeBase::RefreshPoliceSpectate()
{
	const ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Hiding) // 숨는 시간에만 경찰이 도둑을 관전
	{
		return;
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

		if (CIPlayerState && CIPlayerState->PlayerRole == ECIPlayerRole::Police && !RemovedPlayers.Contains(CIPlayerState))
		{
			// 경찰마다 A/D로 고른 도둑을 유지하면서 갱신
			ApplySpectateView(PlayerController, GetSpectateTargetFor(PlayerController));
		}
	}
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
	// 포기한 사람만 빠짐. 그 역할이 0명이 되면 그 역할 패배
	HandlePlayerLeave(Player, ECIMatchEndReason::Forfeited, true);
}

void ACIGameModeBase::OnChaseTimeOver()
{
	EndMatch(ECIPlayerRole::Police, ECIMatchEndReason::TimeOver); // 시간 종료. 경찰 승
}

void ACIGameModeBase::Logout(AController* Exiting)
{
	// 나간 사람만 빠짐. 캐릭터는 아래 Super::Logout에서 엔진이 제거함
	HandlePlayerLeave(Exiting, ECIMatchEndReason::Disconnected, false);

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

bool ACIGameModeBase::PlayerCanRestart_Implementation(APlayerController* Player)
{
	ACIPlayerState* CIPlayerState = Player ? Player->GetPlayerState<ACIPlayerState>() : nullptr;

	// 포기 또는 나감으로 빠진 플레이어는 다시 스폰 불가
	if (CIPlayerState && RemovedPlayers.Contains(CIPlayerState))
	{
		return false;
	}

	// 체포됐거나 탈출한 도둑은 다시 스폰 불가
	if (const ACIGameStateBase* CIGameState = GetCIGameState())
	{
		for (const FCIThiefState& State : CIGameState->ThiefStates)
		{
			if (State.PlayerState == CIPlayerState && State.Status != ECIThiefStatus::Active)
			{
				return false;
			}
		}
	}

	return Super::PlayerCanRestart_Implementation(Player); // 나머지는 엔진 기본 판단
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

			if (APawn* Pawn = PlayerController->GetPawn()) // 캐릭터가 있는 플레이어만 자기 시점으로
			{
				PlayerController->SetViewTarget(Pawn);
				PlayerController->ClientSetViewTarget(Pawn);
			}
		}
	}

	CIGameState->SetMatchResult(InWinnerRole, InEndReason); // 결과 기록
	CIGameState->SetPhase(ECIMatchPhase::MatchEnd, 0.0); // 다음 단계로 설정

    // 서버의 승패 확정 시점부터 30초 후, 서버 초기화를 진행.
    if (GetNetMode() == NM_DedicatedServer)
    {
        GetWorldTimerManager().SetTimer(MatchReturnTimer, this,
            &ThisClass::ReturnPlayersAfterMatch, 30.f, false);
        UE_LOG(LogTemp, Display, TEXT("[MatchReset] Match ended; returning clients in 60 seconds."));
    }

    if (bOpeningInProgress) FinishOpening(); // 중도 퇴장 시에도 카메라와 입력을 돌려놓음
    // 종료 사유에 맞는 결과 장면만 재생함
    if (InEndReason == ECIMatchEndReason::FoundInHiding) BeginOpening(true);
    else if (InEndReason == ECIMatchEndReason::Escaped) BeginOpening(false, true);
    else if (InEndReason == ECIMatchEndReason::Arrested || InEndReason == ECIMatchEndReason::TimeOver)
        BeginOpening(false, false, true);
}

void ACIGameModeBase::ReturnPlayersAfterMatch()
{
    // 엔진의 기존 Client RPC가 접속을 해제하고 GameDefaultMap(MainMenu)으로 이동.
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* Player = It->Get();
        if (IsValid(Player) && Player->GetNetConnection())
        {
            Player->ClientReturnToMainMenuWithTextReason(FText::GetEmpty());
        }
    }

    UE_LOG(LogTemp, Display, TEXT("[MatchReset] 60 seconds elapsed; returning remaining clients to main menu."));

    // 정상적인 복귀 RPC 전달을 기다리고, 응답 없는 연결도 5초 뒤 서버에서 종료.
    DisconnectDeadline = GetWorld()->GetTimeSeconds() + 5.0;
    GetWorldTimerManager().SetTimer(MatchResetCheckTimer, this,
        &ThisClass::CheckMatchServerReset, 0.25f, true);
}

void ACIGameModeBase::CheckMatchServerReset()
{
    // Logout 안에서는 퇴장 중인 Controller가 남을 수 있어 다음 틱들에서 실제 연결을 확인.
    UNetDriver* Driver = GetWorld()->GetNetDriver();
    if (Driver && !Driver->ClientConnections.IsEmpty())
    {
        if (GetWorld()->GetTimeSeconds() >= DisconnectDeadline)
        {
            // 정리 중 원본 연결 배열이 바뀌므로 복사본을 순회.
            const auto Connections = Driver->ClientConnections;
            for (UNetConnection* Connection : Connections)
            {
                if (IsValid(Connection))
                {
                    Connection->CleanUp();
                }
            }
        }
        return;
    }

    if (UCIGameInstance* Instance = GetGameInstance<UCIGameInstance>())
    {
        Instance->ResetMatchEntry();
    }

    // 새 월드의 GameMode/GameState로 경기 상태를 초기화.
    bUseSeamlessTravel = false;
    if (GetWorld()->ServerTravel(TEXT("/Game/YunHongIn/Maps/L_Lobby"), true))
    {
        GetWorldTimerManager().ClearTimer(MatchResetCheckTimer);
        UE_LOG(LogTemp, Display, TEXT("[MatchReset] All clients disconnected; loading a fresh lobby."));
    }
    else
    {
        GetWorldTimerManager().ClearTimer(MatchResetCheckTimer);
        UE_LOG(LogTemp, Error, TEXT("[MatchReset] Could not start lobby travel."));
    }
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
    // 개인 연출 중 최종 체포가 발생해도 전체 결과 컷신으로 정상 전환함
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (ACatch_ItPlayerController* PC = Cast<ACatch_ItPlayerController>(It->Get())) PC->FinishPersonalHidingCapture();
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

void ACIGameModeBase::ReportHidingArrest(APlayerState* FoundThief, APlayerController* CatchingPolice)
{
	ACIGameStateBase* CIGameState = GetCIGameState();
	if (!CIGameState || CIGameState->Phase != ECIMatchPhase::Chasing) // 추격 중이 아니면 리턴
	{
		return;
	}

	if (!CIGameState->SetThiefStatus(FoundThief, ECIThiefStatus::Arrested)) // 활동 중인 도둑이 아니면 무시
	{
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[Thief] 은신 발각 체포: %s"), *GetNameSafe(FoundThief));

	CheckAllThievesArrested(ECIMatchEndReason::FoundInHiding); // 마지막 체포였다면 은신 발각 컷신으로 종료

	if (CIGameState->Phase != ECIMatchPhase::MatchEnd) // 경기가 계속되면 잡힌 도둑 제거
	{
        RemoveArrestedThief(FoundThief);
        // 중간 체포는 당사자 둘에게만 보냄. 다른 경찰/도둑의 타이머와 입력은 그대로 둠
        if (ACatch_ItPlayerController* ThiefPC = Cast<ACatch_ItPlayerController>(FoundThief->GetPlayerController()))
            ThiefPC->BeginPersonalHidingCapture();
        const ACIPlayerState* PoliceState = CatchingPolice ? CatchingPolice->GetPlayerState<ACIPlayerState>() : nullptr;
        if (PoliceState && PoliceState->PlayerRole == ECIPlayerRole::Police)
            if (ACatch_ItPlayerController* PolicePC = Cast<ACatch_ItPlayerController>(CatchingPolice))
                PolicePC->BeginPersonalHidingCapture();
	}
}

void ACIGameModeBase::HandleThiefHealthChanged(int32 NewHealth, int32 MaxHealth)
{
    const ACIGameStateBase* State = GetCIGameState();
    // 서버의 체력이 0이 됐을 때만 확인함. 첫 피격이나 이미 끝난 경기는 제외함
    if (NewHealth > 0 || !State || State->Phase != ECIMatchPhase::Chasing) return;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ACIPlayerState* PS = PC ? PC->GetPlayerState<ACIPlayerState>() : nullptr;
		const ACatch_ItCharacter* Character = PC ? Cast<ACatch_ItCharacter>(PC->GetPawn()) : nullptr;
		if (PS && PS->PlayerRole == ECIPlayerRole::Thief && Character && Character->IsOutOfHealth())
		{
			// HP가 0인 도둑을 전부 보고함. 이미 체포된 도둑은 SetThiefStatus에서 걸러짐
			ReportArrest(PS);
		}
	}
}

void ACIGameModeBase::RefreshAfterPersonalCutscene()
{
	RefreshAllSpectators();
	ScheduleSpectateRefresh();
}
