// CILobbyGameMode.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode/CITypes.h"
#include "CILobbyGameMode.generated.h"

class APlayerState;

// 로비의 모든 플레이어가 역할을 선택한 후 10초가 지나면 서버 이동이 시작.
UCLASS()
class CATCH_IT_API ACILobbyGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACILobbyGameMode();

    // 로비 정원이 찼으면 접속 요청을 거절한다.
    virtual void PreLogin(const FString& Options, const FString& Address,
        const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

    // 동시에 접속한 요청도 실제 입장 직전에 정원을 다시 검사한다.
    virtual APlayerController* Login(UPlayer* NewPlayer, ENetRole InRemoteRole,
        const FString& Portal, const FString& Options,
        const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

	// 플레이어가 로비에 접속했을 때 호출되는 함수.
    virtual void PostLogin(APlayerController* NewPlayer) override;
	// 플레이어가 로비에서 나갔을 때 호출되는 함수.
    virtual void Logout(AController* Exiting) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 플레이어의 역할이 변경되었을 때 호출되는 함수.
    UFUNCTION()
    void HandlePreferredRoleChanged(ECIPlayerRole NewRole);

	// 로비의 모든 플레이어가 역할을 선택했는지 확인하는 함수.
    bool HaveAllPlayersSelectedRole(const APlayerState* ExcludedPlayer = nullptr) const;
	// 로비의 모든 플레이어가 역할을 선택한 후 10초가 지나면 서버 이동이 시작되도록 타이머를 설정하는 함수.
    void UpdateTravelCountdown(const APlayerState* ExcludedPlayer = nullptr);
    //
    void TravelToMuseum();

    static constexpr int32 MaxLobbyPlayers = 4;

    FTimerHandle TravelTimer;
    bool bTravelRequested = false;
};
