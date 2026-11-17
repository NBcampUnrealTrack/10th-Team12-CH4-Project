#include "State/CIPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "State/CIGameStateBase.h"
#include "GameMode/CILobbyGameMode.h"
#include "Engine/World.h"

void ACIPlayerState::ServerSelectRole_Implementation(ECIPlayerRole NewRole)
{
    // 경찰 또는 도둑 인지 확인.
    if (NewRole != ECIPlayerRole::Police &&
        NewRole != ECIPlayerRole::Thief)
    {
        return;
    }

    // 로비에서 게임 시작 카운트다운 중이라면 역할 변경을 막는다.
    // 서버의 GameMode인지 확인.
    if (GetWorld()->GetAuthGameMode<ACILobbyGameMode>())
    {
        const ACIGameStateBase* LobbyState =
            GetWorld()->GetGameState<ACIGameStateBase>();

        // 서버의 CIGameStateBase가 유효하고 게임의 상태가 Countdown인지 확인.
        if (LobbyState && LobbyState->Phase == ECIMatchPhase::Countdown)
        {
            // 게임의 상태가 Countdown인 경우, 역할 변경을 하지 않는다.
            return;
        }
    }

    PreferredRole = NewRole;    // 희망 역할 저장
    OnRep_PreferredRole();      // 희망 역할 델리게이트
}

void ACIPlayerState::ServerSetLobbyReady_Implementation(bool bNewReady)
{
    // 로비에서만 Ready 상태를 변경할 수 있도록 CILobbyGameMode를 확인.
	// 비활성화 되어있는 플레이어 확인.
	// 이미 Ready 상태가 변경되어있는지 확인.
    if (!GetWorld()->GetAuthGameMode<ACILobbyGameMode>() || IsInactive())
    {
        return;
    }

    bLobbyReady = bNewReady;
    OnRep_LobbyReady(); // 서버에서도 GameMode에 준비 상태 변경을 알린다.
    ForceNetUpdate();
}

void ACIPlayerState::OnRep_LobbyReady()
{
    OnLobbyReadyChanged.Broadcast(bLobbyReady);
}

void ACIPlayerState::SetPlayerRole(ECIPlayerRole NewRole)
{
	if (!HasAuthority()) // 서버가 아니면 리턴
	{
		return;
	}

	PlayerRole = NewRole; // 최종 역할 저장
	OnRep_PlayerRole(); // 최종 역할 델리게이트
}

void ACIPlayerState::OnRep_PreferredRole() // 희망 역할 델리게이트
{
	OnPreferredRoleChanged.Broadcast(PreferredRole);
}

void ACIPlayerState::OnRep_PlayerRole() // 최종 역할 델리게이트
{
	OnPlayerRoleChanged.Broadcast(PlayerRole);
}

void ACIPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const // 복제 목록 등록
{
	// 부모 클래스 복제
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// 만든 변수 복제
	DOREPLIFETIME(ACIPlayerState, PreferredRole);
	DOREPLIFETIME(ACIPlayerState, PlayerRole);
    DOREPLIFETIME(ACIPlayerState, bLobbyReady);
}

void ACIPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState); // 부모 클래스 복사

	if (ACIPlayerState* NewPlayerState = Cast<ACIPlayerState>(PlayerState)) // 새 PlayerState가 우리 클래스일 때 선택 역할과 최종 역할을 복사
	{
		NewPlayerState->PreferredRole = PreferredRole;
        NewPlayerState->PlayerRole = PlayerRole;
        // 로비 준비 상태는 다음 맵의 새 PlayerState로 복사하지 않는다.
	}
}