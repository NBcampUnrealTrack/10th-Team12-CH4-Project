// CILobbyGameMode.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode/CITypes.h"
#include "CILobbyGameMode.generated.h"

class APlayerState;

UCLASS()
class CATCH_IT_API ACILobbyGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACILobbyGameMode();

	// 로비 정원을 확인하고 정원이 초과되면 에러 메시지를 로그에 출력하는 함수.
    virtual void PreLogin(const FString& Options, const FString& Address,
        const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

    // 동시 접속 요청을 한 경우를 위해 실제 입장 직전에 정원을 다시 검사하는 함수.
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
	// 플레이어의 준비 상태가 변경되었을 때 호출되는 함수.
    UFUNCTION()
    void HandleLobbyReadyChanged(bool bNewReady);

	// 로비의 모든 플레이어가 준비를 완료했는지 확인하는 함수.
    bool HaveAllPlayersReady(const APlayerState* ExcludedPlayer = nullptr) const;
	// 로비의 모든 플레이어가 준비를 완료한 후 10초가 지나면 서버 이동이 시작되도록 타이머를 설정하는 함수.
    void UpdateTravelCountdown(const APlayerState* ExcludedPlayer = nullptr);
	// 게임 레벨이 제대로 할당 되어 있을 경우, 레벨 이동을 수행하는 함수.
    void TravelToMuseum();

    // 미선택자에게 역할 배정하는 함수.
    void AssignUnselectedRoles(const APlayerState* ExcludedPlayer = nullptr);

private:
	// 최대 로비 플레이어 수
    // 설정 가능 최대 정원: 0 ~ 255
    static constexpr uint8 MaxLobbyPlayers = 4;

    FTimerHandle TravelTimer;
    bool bTravelRequested = false;
};
