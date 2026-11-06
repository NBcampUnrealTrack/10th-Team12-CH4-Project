#pragma once

#include "Blueprint/UserWidget.h"
#include "TimerManager.h"
#include "CIDisplaySettingsWidget.generated.h"

class UButton;
class UComboBoxString;
class UTextBlock;

// 메인 메뉴와 경기 메뉴에서 같이 쓰는 화면 설정
UCLASS()
class CATCH_IT_API UCIDisplaySettingsWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeDestruct() override;

private:
    // 현재 모니터에서 지원하는 해상도를 목록에 넣음
    void RefreshResolutions();
    void RefreshSelection();
    void UpdateConfirmation();

    UFUNCTION()
    void ModeChanged(FString Selection, ESelectInfo::Type SelectionType);
    UFUNCTION()
    void ApplyDisplay();
    UFUNCTION()
    void ConfirmDisplay();
    UFUNCTION()
    void RevertDisplay();

    UPROPERTY(Transient)
    TObjectPtr<UComboBoxString> ModeBox;
    UPROPERTY(Transient)
    TObjectPtr<UComboBoxString> ResolutionBox;
    UPROPERTY(Transient)
    TObjectPtr<UButton> ApplyButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> ConfirmButton;
    UPROPERTY(Transient)
    TObjectPtr<UButton> RevertButton;
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StatusText;

    TArray<FIntPoint> Resolutions;
    FTimerHandle ConfirmationTimer;

    // 적용 전 값을 기억했다가 확인 없이 나가면 되돌림
    FIntPoint PreviousResolution = FIntPoint::ZeroValue;
    int32 PreviousMode = 2;
    double ConfirmationDeadline = 0.0;
    bool bPendingConfirmation = false;
};
