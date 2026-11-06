//게임 스테이트, 플레이어 스테이트 설정하는 클래스
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode/CITypes.h"
#include "CIGameModeBase.generated.h"


class ACIGameStateBase;

UCLASS()
class CATCH_IT_API ACIGameModeBase : public AGameModeBase
{
	GENERATED_BODY()
	
public:
	ACIGameModeBase();
	
    virtual void InitGameState() override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

    // 준비 완료 RPC를 받은 컨트롤러가 호출. 서버에서 유효성을 확인한다.
    bool NotifyPlayerEnteredMatch(APlayerController* Player);

	UFUNCTION(BlueprintCallable)
	void ReportArrest(); // 경찰이 도둑을 체포했을 때 호출

	UFUNCTION(BlueprintCallable)
	void ReportEscape(); // 도둑이 탈출했을 때 호출

	void OnChaseTimeOver(); // 추격 시간 종료. 경찰 승
protected:
	ACIGameStateBase* GetCIGameState() const;

	void EndMatch(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason);

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double HidingDuration = 30.0; // 숨는 시간 

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double ChasingDuration = 180.0; // 추격 시간

	FTimerHandle PhaseTimerHandle; // 단계 전환용 타이머
private:
    void TryStartHiding();
};
