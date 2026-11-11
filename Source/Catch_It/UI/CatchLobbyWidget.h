// CatchLobbyWidget.h

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameMode/CITypes.h"
#include "CatchLobbyWidget.generated.h"

class UButton;
class UVerticalBox;
class UTextBlock;
class UBorder;

UCLASS(Blueprintable)
class CATCH_IT_API UCatchLobbyWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    // 플레이어 화면에 UI를 생성할 때 호출되는 함수.
    virtual void NativeConstruct() override;
	// 플레이어 화면에서 UI가 제거될 때 호출되는 함수.
    virtual void NativeDestruct() override;

private:
	// 플레이어가 경찰 역할을 선택할 때 호출되는 함수.
    UFUNCTION()
    void SelectPolice();
	// 플레이어가 도둑 역할을 선택할 때 호출되는 함수.
    UFUNCTION()
    void SelectThief();
    // 플레이어가 Ready 버튼을 눌렀을 때, 호출되는 함수.
    UFUNCTION()
    void OnClickReady();
    // 플레이어가 로비로 나가기 버튼을 눌렀을 때, 호출되는 함수.
    UFUNCTION()
    void OnClickLeaveLobby();

	// 플레이어가 선택한 역할을 서버에 전달하는 함수.
    void SelectRole(ECIPlayerRole Role);
	// 대기방 UI를 새로고침하는 함수.
    void RefreshLobby();
	// 게임 시작 타이머를 업데이트하는 함수.
    void RefreshCountdown();

private:
    FTimerHandle RefreshTimer;
    FString LastRoster;

	// 서버에 접속한 플레이어 목록.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> PlayerList;
	// 경찰 역할 선택 버튼.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> PoliceButton;
	// 도둑 역할 선택 버튼.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ThiefButton;
	// 접속한 플레이어 수.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PlayerCount;
	// 경찰 역할 선택 버튼 라벨.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PoliceButtonLabel;
	// 도둑 역할 선택 버튼 라벨.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ThiefButtonLabel;
	// 경찰 역할 카드.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UBorder> PoliceCard;
	// 도둑 역할 카드.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UBorder> ThiefCard;
	// 서버 이동 카운트다운 텍스트 블록.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> CountdownText;
    // 게임 준비 버튼.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ReadyButton;
    // 버튼의 준비 완료 표시를 갱신할 라벨.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ReadyButtonLabel;
    // MainMenu로 나가는 버튼.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> LeaveLobbyButton;

	// 서버 연결 상태를 표시하는 텍스트 블록. (선택적 바인딩)
    UPROPERTY(Transient, meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> StatusText;
};
