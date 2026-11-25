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

    // 메인 메뉴에서는 설정창만 띄우고 닫을 때 원래 위젯으로 포커스 돌려줌
    void ShowSettingsForMenu(UUserWidget* InReturnWidget);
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
    UFUNCTION()
    void LanguageChanged(FString Selection, ESelectInfo::Type SelectionType);


    UPROPERTY(Transient)
    TObjectPtr<UVerticalBox> Panel;

    UPROPERTY(Transient)
    TWeakObjectPtr<UUserWidget> ReturnWidget;

    bool bSubpage = false;
    bool bResult = false;
};
