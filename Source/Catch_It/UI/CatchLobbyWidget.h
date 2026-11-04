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
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UVerticalBox> PlayerList;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UButton> PoliceButton;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UButton> ThiefButton;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> PlayerCount;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> StatusText;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> PoliceLabel;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> ThiefLabel;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UBorder> PoliceCard;
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UBorder> ThiefCard;

	// 서버 이동 카운트다운 텍스트 블록.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> CountdownText;
};
