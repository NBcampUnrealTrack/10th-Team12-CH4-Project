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
	
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

    // 준비 완료 RPC를 받은 컨트롤러가 호출. 서버에서 유효성을 확인한다.
    bool NotifyPlayerEnteredMatch(APlayerController* Player);

	UFUNCTION(BlueprintCallable)
	void StartMatch();	// 게임이 시작될 때, 호출

	UFUNCTION(BlueprintCallable)
	void ReportArrest(); // 경찰이 도둑을 체포했을 때, 호출

	UFUNCTION(BlueprintCallable)
	void ReportEscape(); // 도둑이 탈출했을 때, 호출

	UFUNCTION(BlueprintCallable)
	void ReportKeyCollected(); // 도둑이 열쇠를 주웠을 때 호출

	// 진행 중인 경기에서만 포기 처리
	void ReportForfeit(APlayerController* Player);

protected:
	ACIGameStateBase* GetCIGameState() const;

	void OnChaseTimeOver(); // 추격 시간 종료. 경찰 승

	virtual void Logout(AController* Exiting) override; // 플레이어가 나갔을 때 호출. 나간 플레이어 패배

	void StartHiding();     // 숨는 시간 시작
	void StartPreChase();   // 추격 직전 대기 시작
	void StartChasing();    // 추격 시작

	void BeginPoliceSpectate(); // 경찰 시점을 도둑 캐릭터로 전환 (Hiding 시작 시)
	void EndPoliceSpectate();   // 경찰 시점을 자기 캐릭터로 되돌리고 검은 화면 (PreChase 시작 시)
	void DeployPolice();        // 경찰을 투입 위치로 이동하고 화면 복구 (Chasing 시작 시)

	APawn* FindThiefPawn() const; // 도둑 캐릭터 찾기 1대1 기준.

	void EndMatch(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason); // 매치 종료 처리

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double HidingDuration = 25.0; // 숨는 시간 

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double PreChaseDuration = 5.0; // 추격 직전 대기 시간

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double ChasingDuration = 180.0; // 추격 시간

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	FName PoliceDeployTag = TEXT("PoliceDeploy");

	FTimerHandle PhaseTimerHandle; // 단계 전환용 타이머

private:
	// 도둑 준비 시간을 시작하는 함수.
    void TryStartHiding();
    // 배치 수신이 끝나기 전 직접 시작 요청이 오면 잠깐 기다림
    FTimerHandle FurnitureReadyTimer;
};
