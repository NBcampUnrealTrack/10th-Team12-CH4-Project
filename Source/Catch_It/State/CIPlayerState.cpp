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
    // 외형과 최종 역할은 서버에서만 결정한다.
    if (!HasAuthority())
    {
        return;
    }

    // 이미 같은 역할의 외형을 배정받았다면 다시 뽑지 않는다.
    if (PlayerRole == NewRole &&
        CharacterAppearance.CharacterId != INDEX_NONE)
    {
        return;
    }

    PlayerRole = NewRole;
    CharacterAppearance = FCICharacterAppearance();

    if (NewRole == ECIPlayerRole::Police ||
        NewRole == ECIPlayerRole::Thief)
    {
        // 경찰: 머리 색상 4종
        // 도둑: 캐릭터 모델 6종
        const int32 VariantCount =
            NewRole == ECIPlayerRole::Police ? 4 : 6;

        // 이미 다른 플레이어에게 배정된 번호를 수집한다.
        TSet<int32> UsedIds;

        const ACIGameStateBase* MatchState =
            GetWorld()
            ? GetWorld()->GetGameState<ACIGameStateBase>()
            : nullptr;

        if (MatchState)
        {
            for (APlayerState* OtherState : MatchState->PlayerArray)
            {
                const ACIPlayerState* Other =
                    Cast<ACIPlayerState>(OtherState);

                if (!Other ||
                    Other == this ||
                    Other->PlayerRole != NewRole)
                {
                    continue;
                }

                const int32 UsedId =
                    NewRole == ECIPlayerRole::Police
                    ? Other->CharacterAppearance.HairColorId
                    : Other->CharacterAppearance.CharacterId;

                if (UsedId >= 0)
                {
                    UsedIds.Add(UsedId);
                }
            }
        }

        // 아직 사용하지 않은 외형 번호만 후보로 등록한다.
        TArray<int32> AvailableIds;

        for (int32 Id = 0; Id < VariantCount; ++Id)
        {
            if (!UsedIds.Contains(Id))
            {
                AvailableIds.Add(Id);
            }
        }

        // 모든 외형이 사용 중일 때만 중복을 허용한다.
        const int32 SelectedId = AvailableIds.IsEmpty()
            ? FMath::RandRange(0, VariantCount - 1)
            : AvailableIds[
                FMath::RandRange(0, AvailableIds.Num() - 1)
            ];

        if (NewRole == ECIPlayerRole::Police)
        {
            // 경찰은 모두 같은 모델을 사용한다.
            CharacterAppearance.CharacterId = 0;
            CharacterAppearance.HairColorId = SelectedId;
        }
        else
        {
            // 도둑은 서로 다른 모델을 배정받는다.
            CharacterAppearance.CharacterId = SelectedId;
            CharacterAppearance.HairColorId = INDEX_NONE;
        }
    }

    // 서버에서도 외형 및 역할 변경 이벤트를 발생시킨다.
    OnRep_CharacterAppearance();
    OnRep_PlayerRole();

    // 변경된 값을 클라이언트에 전달한다.
    ForceNetUpdate();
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
    DOREPLIFETIME(ACIPlayerState, CharacterAppearance);
}

void ACIPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState); // 부모 클래스 복사

	if (ACIPlayerState* NewPlayerState = Cast<ACIPlayerState>(PlayerState)) // 새 PlayerState가 우리 클래스일 때 선택 역할과 최종 역할을 복사
	{
		NewPlayerState->PreferredRole = PreferredRole;
        NewPlayerState->PlayerRole = PlayerRole;
        // 로비 준비 상태는 다음 맵의 새 PlayerState로 복사하지 않는다.
        // Seamless Travel 후에도 서버가 배정한 외형을 유지한다.
        NewPlayerState->CharacterAppearance = CharacterAppearance;
	}
}

void ACIPlayerState::OnRep_CharacterAppearance()
{
    // 복제된 외형 번호를 Character에 전달한다.
    OnCharacterAppearanceChanged.Broadcast(
        CharacterAppearance.CharacterId,
        CharacterAppearance.HairColorId
    );
}