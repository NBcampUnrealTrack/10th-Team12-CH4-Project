// CILobbyGameMode.cpp


#include "GameMode/CILobbyGameMode.h"
#include "Controller/CILobbyPlayerController.h"
#include "State/CIPlayerState.h"
#include "State/CIGameStateBase.h"
#include "Engine/World.h"
#include "Instance/CIGameInstance.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

ACILobbyGameMode::ACILobbyGameMode()
{
	// 로비 게임 모드에서 사용할 플레이어 컨트롤러, 플레이어 상태, 게임 상태 클래스를 설정.
    PlayerControllerClass = ACILobbyPlayerController::StaticClass();
    PlayerStateClass = ACIPlayerState::StaticClass();
    GameStateClass = ACIGameStateBase::StaticClass();

	// 로비 게임 모드에서는 기본 폰을 사용하지 않는다.
    DefaultPawnClass = nullptr;
	// 로비 게임 모드에서는 Seamless Travel을 사용하도록 설정.
    bUseSeamlessTravel = true;
}

void ACILobbyGameMode::PreLogin(const FString& Options, const FString& Address,
    const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);

    // 접속 오류가 없을 경우, 모든 인원수가 정원을 초과했는지 검사.
    if (ErrorMessage.IsEmpty() && GetNumPlayers() + GetNumSpectators() >= MaxLobbyPlayers)
    {
        ErrorMessage = TEXT("LobbyFull");
        UE_LOG(LogTemp, Display, TEXT("[Lobby] Connection rejected: lobby is full (%d players)."), MaxLobbyPlayers);
    }
}

APlayerController* ACILobbyGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole,
    const FString& Portal, const FString& Options,
    const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    // PreLogin 이후 다른 플레이어가 먼저 입장했을 수 있으므로 다시 검사한다.
    if (GetNumPlayers() + GetNumSpectators() >= MaxLobbyPlayers)
    {
        ErrorMessage = TEXT("LobbyFull");
        UE_LOG(LogTemp, Display, TEXT("[Lobby] Login rejected: lobby is full (%d players)."), MaxLobbyPlayers);

		// 정원을 초과 했으므로 nullptr을 반환하여 접속을 거부.
        return nullptr;
    }

    return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
}

void ACILobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    if (ACIPlayerState* PlayerState = NewPlayer->GetPlayerState<ACIPlayerState>())
    {
        // 델리게이트를 사용해 플레이어의 준비 상태를 전달 받는다.
		// 플레이어의 준비 상태가 변경되었을 때 HandleLobbyReadyChanged 함수를 호출하도록 이벤트를 바인딩.
        PlayerState->OnLobbyReadyChanged.AddUniqueDynamic(
            this, &ThisClass::HandleLobbyReadyChanged);
    }

	// 로비의 모든 플레이어가 준비를 완료했는지 확인하고, 서버 이동 타이머를 업데이트.
    UpdateTravelCountdown();
}

void ACILobbyGameMode::Logout(AController* Exiting)
{
	// 로비에서 나가는 플레이어의 PlayerState를 가져온다.
    ACIPlayerState* ExitingState = Exiting->GetPlayerState<ACIPlayerState>();
    if (ExitingState)
    {
		// 로비에서 나가는 플레이어의 이벤트 바인딩을 해제.
        ExitingState->OnLobbyReadyChanged.RemoveDynamic(
            this, &ThisClass::HandleLobbyReadyChanged);
    }

    Super::Logout(Exiting);

    // 이미 게임 레벨로 이동 중이면 로비의 상태와 타이머를 다시 변경하지 않는다.
    if (bTravelRequested)
    {
        return;
    }

    // 퇴장으로 인원이 달라졌으므로 기존 카운트다운을 취소.
    GetWorldTimerManager().ClearTimer(TravelTimer);
    if (ACIGameStateBase* LobbyState = GetGameState<ACIGameStateBase>())
    {
        if (LobbyState->Phase == ECIMatchPhase::Countdown)
        {
            // 역할 변경 차단을 해제한 뒤 남은 인원에 맞게 역할을 재분배.
            LobbyState->SetPhase(ECIMatchPhase::WaitingForPlayers, 0.0);
            LobbyState->ForceNetUpdate();
        }
    }

    // 퇴장자를 제외하고 2명 이상이 모두 Ready이면 역할 재분배 후 5초를 새로 시작.
    UpdateTravelCountdown(ExitingState);
}

void ACILobbyGameMode::HandleLobbyReadyChanged(bool bNewReady)
{
	// 플레이어의 준비 상태가 변경되었을 때, 로비의 모든 플레이어가 준비를 완료했는지 확인하고, 서버 이동 타이머를 업데이트.
    UpdateTravelCountdown();
}

bool ACILobbyGameMode::HaveAllPlayersReady(const APlayerState* ExcludedPlayer) const
{
	// GameState가 없을 경우, 동작하지 않도록 false를 반환.
    if (!GameState)
    {
        return false;
    }

    int32 PlayerCount = 0;
    // 모든 PlayerState를 순회 하면서 준비가 됬는지 확인.
    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
		// 로비에서 나가는 플레이어를 제외하고, 유효하지 않거나 비활성화된 플레이어는 건너뛴다.
        if (!IsValid(PlayerState) || PlayerState == ExcludedPlayer || PlayerState->IsInactive())
        {
            continue;
        }

        ++PlayerCount;
        const ACIPlayerState* LobbyPlayer = Cast<ACIPlayerState>(PlayerState);

		// 로비 플레이어가 유효하지 않거나, 준비를 완료하지 않은 경우, false를 반환.
        if (!LobbyPlayer || !LobbyPlayer->bLobbyReady)
        {
            return false;
        }
    }

	// 로비에 플레이어가 2명 이상 존재하는 경우에만 true를 반환.
    return PlayerCount > 1;
}

void ACILobbyGameMode::AssignUnselectedRoles(const APlayerState* ExcludedPlayer)
{
    int8 PoliceCount = 0;
    int8 ThiefCount = 0;
    TArray<ACIPlayerState*> UnselectedPlayers;

    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        // 해당 PlayerState가 유효하지 않거나, 로비에서 나간 플레이어 이거나, 비활성화된 플레이어 일 경우.
        if (!IsValid(PlayerState) || PlayerState == ExcludedPlayer || PlayerState->IsInactive())
        {
            continue;
        }

        ACIPlayerState* CIPlayerState = Cast<ACIPlayerState>(PlayerState);
        // CIPlayerState가 유효하지 않은 경우.
        if (!CIPlayerState)
        {
            continue;
        }

        if (CIPlayerState->PreferredRole == ECIPlayerRole::Police)
        {
            // 해당 플레이어가 경찰을 선택했을 경우.
            PoliceCount++;
        }
        else if (CIPlayerState->PreferredRole == ECIPlayerRole::Thief)
        {
            // 해당 플레이어가 도둑을 선택했을 경우.
            ThiefCount++;
        }
        else
        {
            // 선택을 하지 않은 경우.
            UnselectedPlayers.Add(CIPlayerState);
        }
    }

    for (ACIPlayerState* Player : UnselectedPlayers)
    {
        // 경찰 수와 도둑 수를 확인하여 역할 미선택 플레이어에게 할당할 역할을 저장.
        const ECIPlayerRole AssignedRole = PoliceCount < ThiefCount ? ECIPlayerRole::Police : ECIPlayerRole::Thief;

        // 해당 플레이어의 역할을 서버에 업데이트.
        Player->ServerSelectRole(AssignedRole);
        Player->ForceNetUpdate();

        if (AssignedRole == ECIPlayerRole::Police)
        {
            // 다음 역할 미선택 플레이어의 역할 배정을 위해 경찰 수 업데이트.
            PoliceCount++;
        }
        else
        {
            // 다음 역할 미선택 플레이어의 역할 배정을 위해 도둑 수 업데이트.
            ThiefCount++;
        }

        UE_LOG(LogTemp, Display, TEXT("[Lobby] Auto role: %s -> %s"),
            *Player->GetPlayerName(), AssignedRole == ECIPlayerRole::Police ? TEXT("Police") : TEXT("Thief"));
    }

    // 총 플레이어 수 업데이트.
    const int8 PlayerCount = PoliceCount + ThiefCount;
    // 목표 경찰 수 업데이트.
    const int8 TargetPoliceCount = PlayerCount / 2;

    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        // 목표 인원에 도달하면 역할 조정을 종료.
        if (PoliceCount == TargetPoliceCount)
        {
            break;
        }

        // 유효하지 않거나, 나가는 중이거나, 비활성화된 플레이어는 제외.
        if (!IsValid(PlayerState) || PlayerState == ExcludedPlayer || PlayerState->IsInactive())
        {
            continue;
        }

        ACIPlayerState* CIPlayerState = Cast<ACIPlayerState>(PlayerState);
        // CIPlayerState가 유효하지 않은 경우.
        if (!CIPlayerState)
        {
            continue;
        }

        if (PoliceCount > TargetPoliceCount &&
            CIPlayerState->PreferredRole == ECIPlayerRole::Police)
        {
            // 경찰이 목표보다 많으면 경찰 한 명을 도둑으로 변경.
            CIPlayerState->ServerSelectRole(ECIPlayerRole::Thief);
            PoliceCount--;
            ThiefCount++;
        }
        else if (PoliceCount < TargetPoliceCount &&
            CIPlayerState->PreferredRole == ECIPlayerRole::Thief)
        {
            // 경찰이 목표보다 적으면 도둑 한 명을 경찰로 변경.
            CIPlayerState->ServerSelectRole(ECIPlayerRole::Police);
            PoliceCount++;
            ThiefCount--;
        }
        else
        {
            continue;
        }

        CIPlayerState->ForceNetUpdate();
    }
}

void ACILobbyGameMode::UpdateTravelCountdown(const APlayerState* ExcludedPlayer)
{
	// 서버 이동이 이미 요청된 경우, 더 이상 진행하지 않는다.
    if (bTravelRequested)
    {
        return;
    }

	// 게임 시작 타이머를 위한 WorldTimerManager 저장.
    FTimerManager& Timers = GetWorldTimerManager();
    // 준비가 끝나지 않은 경우.
    if (!HaveAllPlayersReady(ExcludedPlayer))
    {
        // 게임 시작 타이머를 초기화.
        Timers.ClearTimer(TravelTimer);
        if (ACIGameStateBase* LobbyState = GetGameState<ACIGameStateBase>())
        {
			// 현재 게임 진행 상태를 Countdown에서 WaitingForPlayers로 변경하고, 남은 시간을 0으로 설정.
            if (LobbyState->Phase == ECIMatchPhase::Countdown)
            {
                LobbyState->SetPhase(ECIMatchPhase::WaitingForPlayers, 0.0);
                LobbyState->ForceNetUpdate();
            }
        }
        return;
    }

	// 게임 시작 타이머가 활성화되어 있지 않은 경우, 타이머 활성화.
    if (!Timers.IsTimerActive(TravelTimer))
    {
        // 전원 준비가 완료되어 카운트다운을 새로 시작할 때만 미선택 역할을 채운다.
        AssignUnselectedRoles(ExcludedPlayer);
		// 게임 진행 상태를 Countdown으로 변경하고, 남은 시간을 10초로 설정.
        if (ACIGameStateBase* LobbyState = GetGameState<ACIGameStateBase>())
        {
            LobbyState->SetPhase(ECIMatchPhase::Countdown, 5.f);
            LobbyState->ForceNetUpdate();
        }

		// 게임 시작 타이머를 10초로 설정.
		// 10초 후에 TravelToMuseum 함수를 호출하도록 타이머 설정.
        Timers.SetTimer(TravelTimer, this, &ThisClass::TravelToMuseum, 5.f, false);
        UE_LOG(LogTemp, Display, TEXT("[Lobby] All players are ready. Server travel in 5 seconds."));
    }
}

void ACILobbyGameMode::TravelToMuseum()
{
	// 서버 이동이 이미 요청되었거나, 준비가 끝나지 않은 경우, 더 이상 진행하지 않는다.
    if (bTravelRequested || !HaveAllPlayersReady())
    {
        return;
    }

    UCIGameInstance* MatchInstance = GetGameInstance<UCIGameInstance>();
    if (!MatchInstance)
    {
        // 접속 요청 플레이어 명단을 저장할 GameInstance가 없음을 알리고 레벨이동 정지.
        UE_LOG(LogTemp, Error, TEXT("[MatchEntry] CIGameInstance is not configured; server travel cancelled."));
        return;
    }

    // 참가자 ID는 Seamless Travel의 PlayerState 복사에서도 유지.
    TArray<int32> MatchPlayerIds;

    // 로비에서 결정된 역할을 실제 게임 역할로 확정하고, 맵 이동 시에도 유지.
    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        if (!IsValid(PlayerState) || PlayerState->IsInactive())
        {
            continue;
        }

        if (ACIPlayerState* CIPlayerState = Cast<ACIPlayerState>(PlayerState))
        {
            // 로비 화면에서 선택한 역할을 확정하고 서버에 업데이트.
            CIPlayerState->SetPlayerRole(CIPlayerState->PreferredRole);
            MatchPlayerIds.Add(CIPlayerState->GetPlayerId());

            UE_LOG(LogTemp, Display, TEXT("[Lobby] Final role: %s -> %s"),
                *CIPlayerState->GetPlayerName(), *UEnum::GetValueAsString(CIPlayerState->PlayerRole));
        }
    }

    // 접속 요청 플레이어 목록을 GameInstance에 저장.
    MatchInstance->InitializeMatchEntry(MatchPlayerIds);
    // 중복 요청을 방지하기 위해 bTravelRequested를 True로 변경.
    bTravelRequested = true;
    UE_LOG(LogTemp, Display, TEXT("[Lobby] Traveling to /Game/Maps/L_CatchIt_HideAndChase_P01"));

    if (!GetWorld()->ServerTravel(TEXT("/Game/Maps/L_CatchIt_HideAndChase_P01")))
    {
        // 이동할 레벨이 없을 경우, 접속 요청 플레이어 목록을 초기화.
        MatchInstance->ResetMatchEntry();
        // 게임 시작 요청을 false로 변경.
        bTravelRequested = false;
        if (ACIGameStateBase* LobbyState = GetGameState<ACIGameStateBase>())
        {
			// 게임 진행 상태를 Countdown에서 WaitingForPlayers로 변경하고, 남은 시간을 0으로 설정.
            LobbyState->SetPhase(ECIMatchPhase::WaitingForPlayers, 0.0);
            LobbyState->ForceNetUpdate();
        }
        UE_LOG(LogTemp, Error, TEXT("[Lobby] Museum server travel could not be started."));
    }
}

void ACILobbyGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 게임이 종료될 때, 게임 시작 타이머를 초기화.
    GetWorldTimerManager().ClearTimer(TravelTimer);
    Super::EndPlay(EndPlayReason);
}