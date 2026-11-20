#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode/CITypes.h"
#include "CIGameModeBase.generated.h"


class ACIGameStateBase;
class ACatch_ItPlayerController;

UCLASS()
class CATCH_IT_API ACIGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACIGameModeBase();
	
    // 본 게임에서는 새 네트워크 접속을 거절.
	// 로비 참가자는 Seamless Travel로 진입.
    virtual void PreLogin(const FString& Options, const FString& Address,
        const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

	// 동시 접속 요청을 한 경우를 위해 실제 입장 직전에 정원을 다시 검사하는 함수.
    virtual APlayerController* Login(UPlayer* NewPlayer, ENetRole InRemoteRole,
        const FString& Portal, const FString& Options,
        const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

    // 준비 완료 RPC를 받은 컨트롤러가 호출. 서버에서 유효성을 확인한다.
    bool NotifyPlayerEnteredMatch(APlayerController* Player);
    // 각 클라이언트의 컷신 로딩 응답을 서버에서 모음
    void NotifyOpeningReady(ACatch_ItPlayerController* Player, bool bSuccess);

	UFUNCTION(BlueprintCallable)
	void ReportArrest(APlayerState* ArrestedThief); // 도둑이 체포됐을 때 호출. 전원 체포 시 경찰 승

	UFUNCTION(BlueprintCallable)
	void ReportEscape(APlayerState* EscapedThief); // 도둑이 탈출했을 때 호출. 한 명이라도 탈출 시 도둑 승

	// 은신 가구에서 잡힌 경우를 일반 공격 체포와 구분함. 전원 체포 시 경찰 승 (FoundInHiding)
	void ReportHidingArrest(APlayerState* FoundThief, APlayerController* CatchingPolice = nullptr);
	// 개인 컷신 뒤 잡힌 도둑의 관전 시점을 다시 맞춤
	void RefreshAfterPersonalCutscene();

	UFUNCTION(BlueprintCallable)
	void ReportKeyCollected(); // 도둑이 열쇠를 주웠을 때 호출

	// 진행 중인 경기에서만 포기 처리
	void ReportForfeit(APlayerController* Player);

	// 관전 대상 도둑 변경 (Direction: -1 이전, +1 다음). 숨는 시간의 경찰, 캐릭터가 없는 도둑(체포, 포기)만 가능
	void CycleSpectateTarget(APlayerController* Spectator, int32 Direction);

protected:
	ACIGameStateBase* GetCIGameState() const;

	void OnChaseTimeOver(); // 추격 시간 종료. 경찰 승

	virtual void Logout(AController* Exiting) override; // 플레이어가 나갔을 때 호출. 그 역할이 0명이 되면 패배

	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override; // 체포,탈출,포기 플레이어는 다시 스폰 불가

	void StartHiding();     // 숨는 시간 시작
	void StartPreChase();   // 추격 직전 대기 시작
	void StartChasing();    // 추격 시작

    // 준비 중 경찰은 별도 대기실에 숨겨 두고 서버 이동도 막음
    void ParkPolice(APlayerController* Player);
	void BeginPoliceSpectate(); // 경찰 시점을 도둑 캐릭터로 전환 (Hiding 시작 시)
	void EndPoliceSpectate();   // 경찰 시점을 자기 캐릭터로 되돌리고 검은 화면 (PreChase 시작 시)
	void DeployPolice();        // 경찰을 투입 위치로 이동하고 화면 복구 (Chasing 시작 시)

	APawn* FindThiefPawn() const; // 도둑 캐릭터 찾기

	void InitThiefList();           // 역할이 도둑인 플레이어로 GameState의 도둑 목록 초기화
	void CheckAllThievesArrested(ECIMatchEndReason InEndReason = ECIMatchEndReason::Arrested); // 활동 중인 도둑이 없으면 경찰 승
	void RemoveArrestedThief(APlayerState* ArrestedThief); // 체포된 도둑의 조종을 끊고(시체로 남김) 관전으로 전환
	APawn* FindActiveThiefPawn() const;                    // 활동 중인 도둑 캐릭터 찾기 (관전 대상)
	void RefreshThiefSpectators();                         // 캐릭터가 없는 도둑(체포, 포기)들의 관전 대상 갱신

	TArray<APawn*> GetActiveThiefPawns() const;              // 활동 중인 도둑 캐릭터 전체 (관전 후보)
	APawn* GetSpectateTargetFor(APlayerController* Spectator); // 이 관전자가 지금 봐야 할 도둑 (A/D로 고른 번호 유지)
	void ApplySpectateView(APlayerController* Spectator, APawn* Target); // 서버와 클라이언트에 관전 대상 적용
	void RefreshAllSpectators();                             // 경찰 관전과 도둑 관전을 모두 갱신 (지연 재지정용)
	void ScheduleSpectateRefresh();                          // 잠시 뒤 관전 대상을 한 번 더 지정 (까만 화면 방지)

	bool IsMatchInProgress() const; // 숨기, 대기, 추격 중이거나 시작 컷신 중인지

	// 한 사람이 경기에서 빠질 때 공통 처리 (나감, 포기). 그 역할이 0명이 되면 그 역할 패배
	void HandlePlayerLeave(AController* Leaving, ECIMatchEndReason InEndReason, bool bDestroyPawn);

	int32 CountRemainingRoleMembers(ECIPlayerRole TargetRole, const AController* Exclude) const; // 그 역할의 남은 인원 (빠진 사람 제외)
	APawn* FindRemainingPolicePawn(const AController* Exclude) const; // 남은 경찰 캐릭터
	void RefreshPoliceSpectate(); // 숨는 시간 중 경찰의 관전 대상을 살아 있는 도둑으로 갱신

	TSet<TWeakObjectPtr<APlayerState>> RemovedPlayers; // 포기 또는 나감으로 경기에서 빠진 플레이어

	TMap<TWeakObjectPtr<APlayerController>, int32> SpectateIndices; // 관전자별로 지금 몇 번째 도둑을 보는지

	FTimerHandle SpectateRefreshTimer; // 관전 대상 재지정용 타이머

	void EndMatch(ECIPlayerRole InWinnerRole, ECIMatchEndReason InEndReason); // 매치 종료 처리

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double HidingDuration = 25.0; // 숨는 시간 

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double PreChaseDuration = 5.0; // 추격 직전 대기 시간

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	double ChasingDuration = 300.0; // 추격 시간

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	FName PoliceDeployTag = TEXT("PoliceDeploy");

	FTimerHandle PhaseTimerHandle; // 단계 전환용 타이머

private:
    // 승패 판정 60초 후 클라이언트를 내보내는 함수.
    void ReturnPlayersAfterMatch();
	// 연결 종료를 확인해 새 로비를 여는 함수.
    void CheckMatchServerReset();

	// 클라이언트 접속 해제 타이머.
    FTimerHandle MatchReturnTimer;
	// 새 로비 확인 타이머.
    FTimerHandle MatchResetCheckTimer;

	// 응답 없는 플레이어 클라이언트 강제 접속 종료 변수.
    double DisconnectDeadline = 0.0;

	// 도둑 준비 시간을 시작하는 함수.
    void TryStartHiding();
    // 배치 수신이 끝나기 전 직접 시작 요청이 오면 잠깐 기다림
    FTimerHandle FurnitureReadyTimer;
    // 컷신 로딩과 재생이 끝난 뒤에만 기존 준비 타이머로 넘어감
    void BeginOpening(bool bForHidingCapture = false, bool bForEscape = false, bool bForCapture = false);
    void FinishOpening();
    bool bOpeningInProgress = false; // 로딩 대기도 진행 중인 컷신에 포함됨
    bool bCaptureSequence = false; // 일반 체포와 시간 초과는 같은 결과 컷신을 씀
    UFUNCTION()
    void HandleThiefHealthChanged(int32 NewHealth, int32 MaxHealth);
    bool bEscapeSequence = false; // 탈출 연출도 준비 단계로 돌아가지 않음
    bool bHidingCaptureSequence = false; // 결과 연출이면 종료 후 준비 단계로 돌아가지 않음
    bool bOpeningCompleted = false; // 같은 매치에서 컷신이 다시 시작되는 것을 막음
    TSet<TWeakObjectPtr<ACatch_ItPlayerController>> OpeningParticipants;
    TSet<TWeakObjectPtr<ACatch_ItPlayerController>> OpeningReadyPlayers; // 준비 응답 중복은 Set으로 제외함
    // X는 기존 이동 모드, Y는 커스텀 이동 모드임. 끝날 때 저장했던 값으로 되돌림
    TMap<TWeakObjectPtr<APawn>, FIntPoint> OpeningMovementModes;
    FTimerHandle OpeningTimer; // 처음에는 로딩 제한, 준비 완료 뒤에는 재생 종료에 사용함

};
