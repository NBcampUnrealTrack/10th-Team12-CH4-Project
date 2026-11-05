#pragma once

#include "Blueprint/UserWidget.h"
#include "CIMatchMenuWidget.generated.h"

class ACIMatchHUD;
class UButton;
class UVerticalBox;

UCLASS()
class CATCH_IT_API UCIMatchMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void ShowMenu();
    void ShowResult(bool bWon, const FText& Reason);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    void ShowPage(const FText& Title, const FText& Detail = FText::GetEmpty());
    UButton* AddButton(const FText& Label);
    ACIMatchHUD* GetMatchHUD() const;

    UFUNCTION()
    void Resume();
    UFUNCTION()
    void ShowSettings();
    UFUNCTION()
    void ShowMenuFromButton();
    UFUNCTION()
    void ConfirmForfeit();
    UFUNCTION()
    void Forfeit();
    UFUNCTION()
    void Leave();
    UFUNCTION()
    void SaveVolume(float Value);
    UFUNCTION()
    void SaveMute(bool bMuted);

    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> Panel;

    bool bSubpage = false;
    bool bResult = false;
};
