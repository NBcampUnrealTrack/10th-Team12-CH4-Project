#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameMode/CITypes.h"
#include "CatchLobbyWidget.generated.h"

class UButton;
class UVerticalBox;
class UTextBlock;
class UBorder;

/** Editable UMG lobby; server-confirmed PreferredRole is the source of truth. */
UCLASS(Blueprintable)
class CATCH_IT_API UCatchLobbyWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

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
    UPROPERTY(Transient, meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> CountdownText;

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

};
