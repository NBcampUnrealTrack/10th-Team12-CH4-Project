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
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    UFUNCTION()
    void SelectPolice();
    UFUNCTION()
    void SelectThief();

    void SelectRole(ECIPlayerRole Role);
    void RefreshLobby();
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

    UPROPERTY(Transient, meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> StatusText;
};
