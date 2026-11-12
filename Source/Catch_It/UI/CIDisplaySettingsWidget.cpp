#include "UI/CIDisplaySettingsWidget.h"
#include "UI/CIGameAudio.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformTime.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "CIDisplaySettings"

namespace CIDisplaySettings
{
    FString ResolutionLabel(const FIntPoint& Size)
    {
        const double Ratio = static_cast<double>(Size.X) / Size.Y;
        FString Aspect;
        if (FMath::Abs(Ratio - 16.0 / 9.0) < 0.01) Aspect = TEXT("16:9");
        else if (FMath::Abs(Ratio - 16.0 / 10.0) < 0.01) Aspect = TEXT("16:10");
        else if (FMath::Abs(Ratio - 4.0 / 3.0) < 0.01) Aspect = TEXT("4:3");
        else if (FMath::Abs(Ratio - 32.0 / 9.0) < 0.01) Aspect = TEXT("32:9");
        else if (Ratio > 2.3 && Ratio < 2.4) Aspect = TEXT("21:9");
        else Aspect = FString::Printf(TEXT("%.2f:1"), Ratio);
        return FString::Printf(TEXT("%d × %d  (%s)"), Size.X, Size.Y, *Aspect);
    }
}

TSharedRef<SWidget> UCIDisplaySettingsWidget::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        UVerticalBox* Layout = WidgetTree->ConstructWidget<UVerticalBox>();
        WidgetTree->RootWidget = Layout;

        auto AddLabel = [this, Layout](const FText& Caption)
        {
            UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
            Text->SetText(Caption);
            Layout->AddChildToVerticalBox(Text)->SetPadding(FMargin(0, 10, 0, 4));
        };
        auto AddButton = [this, Layout](const FText& Caption)
        {
            UButton* Button = WidgetTree->ConstructWidget<UButton>();
            UCIGameAudio::SetButtonClickSound(Button);
            Button->SetBackgroundColor(FLinearColor(0.21f, 0.34f, 0.50f));
            UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
            Text->SetText(Caption);
            Button->SetContent(Text);
            Layout->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 4));
            return Button;
        };

        AddLabel(LOCTEXT("Mode", "화면 모드"));
        ModeBox = WidgetTree->ConstructWidget<UComboBoxString>();
        ModeBox->AddOption(LOCTEXT("Fullscreen", "전체 화면").ToString());
        ModeBox->AddOption(LOCTEXT("Borderless", "테두리 없는 창").ToString());
        ModeBox->AddOption(LOCTEXT("Windowed", "창 모드").ToString());
        Layout->AddChildToVerticalBox(ModeBox);

        AddLabel(LOCTEXT("Resolution", "해상도 · 화면 비율"));
        ResolutionBox = WidgetTree->ConstructWidget<UComboBoxString>();
        ResolutionBox->SetMaxListHeight(190.0f);
        Layout->AddChildToVerticalBox(ResolutionBox);

        // 펼친 목록은 어두운 배경이라 글자를 밝게 맞춤
        for (UComboBoxString* Combo : {ModeBox.Get(), ResolutionBox.Get()})
        {
            FTableRowStyle RowStyle = Combo->GetItemStyle();
            RowStyle.SetTextColor(FSlateColor(FLinearColor::White));
            RowStyle.SetSelectedTextColor(FSlateColor(FLinearColor::White));
            Combo->SetItemStyle(RowStyle);
        }

        StatusText = WidgetTree->ConstructWidget<UTextBlock>();
        StatusText->SetAutoWrapText(true);
        Layout->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0, 8));

        ApplyButton = AddButton(LOCTEXT("Apply", "화면 설정 적용"));
        ConfirmButton = AddButton(LOCTEXT("Confirm", "이 설정 유지"));
        RevertButton = AddButton(LOCTEXT("Revert", "이전 설정으로"));

        ApplyButton->OnClicked.AddDynamic(this, &ThisClass::ApplyDisplay);
        ConfirmButton->OnClicked.AddDynamic(this, &ThisClass::ConfirmDisplay);
        RevertButton->OnClicked.AddDynamic(this, &ThisClass::RevertDisplay);
        RefreshSelection();
        ModeBox->OnSelectionChanged.AddDynamic(this, &ThisClass::ModeChanged);
    }
    return Super::RebuildWidget();
}

void UCIDisplaySettingsWidget::RefreshSelection()
{
    UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
    if (!Settings)
    {
        SetIsEnabled(false);
        return;
    }

    ConfirmButton->SetVisibility(ESlateVisibility::Collapsed);
    RevertButton->SetVisibility(ESlateVisibility::Collapsed);
    ModeBox->SetIsEnabled(true);
    ModeBox->SetSelectedIndex(static_cast<int32>(Settings->GetFullscreenMode()));
    RefreshResolutions();

    // PIE 창은 에디터가 관리해서 해상도 적용은 독립 실행에서만 허용함
    const bool bPIE = GetWorld() && GetWorld()->WorldType == EWorldType::PIE;
    ApplyButton->SetIsEnabled(!bPIE && !Resolutions.IsEmpty());
    if (bPIE)
    {
        StatusText->SetText(LOCTEXT("PIE", "화면 설정 적용은 독립 실행(Standalone Game)이나 패키징한 게임에서 확인해 주세요."));
    }
}

void UCIDisplaySettingsWidget::RefreshResolutions()
{
    UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
    if (!Settings) return;

    Resolutions.Reset();
    ResolutionBox->ClearOptions();
    const FIntPoint Current = Settings->GetScreenResolution();
    const FIntPoint Desktop = Settings->GetDesktopResolution();
    const int32 Mode = ModeBox->GetSelectedIndex();
    if (Mode == static_cast<int32>(EWindowMode::WindowedFullscreen))
    {
        // 테두리 없는 창은 모니터 해상도를 그대로 씀
        if (Desktop.X > 0 && Desktop.Y > 0) Resolutions.Add(Desktop);
        ResolutionBox->SetIsEnabled(false);
        StatusText->SetText(LOCTEXT("Desktop", "테두리 없는 창은 바탕화면 해상도를 사용합니다."));
    }
    else
    {
        TArray<FIntPoint> Supported;
        UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
        for (const FIntPoint& Size : Supported)
        {
            if (Size.X >= 640 && Size.Y >= 480) Resolutions.AddUnique(Size);
        }
        if (Mode == static_cast<int32>(EWindowMode::Windowed))
        {
            for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080),
                FIntPoint(1280, 800), FIntPoint(1920, 1200), FIntPoint(1024, 768), FIntPoint(2560, 1440)})
            {
                if (Size.X <= Desktop.X && Size.Y <= Desktop.Y) Resolutions.AddUnique(Size);
            }
        }
        if (Current.X > 0 && Current.Y > 0) Resolutions.AddUnique(Current);
        Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B)
        {
            return A.X == B.X ? A.Y < B.Y : A.X < B.X;
        });
        ResolutionBox->SetIsEnabled(true);
        StatusText->SetText(FText::GetEmpty());
    }

    for (const FIntPoint& Size : Resolutions)
    {
        ResolutionBox->AddOption(CIDisplaySettings::ResolutionLabel(Size));
    }
    const int32 CurrentIndex = Resolutions.IndexOfByKey(Current);
    if (!Resolutions.IsEmpty()) ResolutionBox->SetSelectedIndex(CurrentIndex == INDEX_NONE ? Resolutions.Num() - 1 : CurrentIndex);
}

void UCIDisplaySettingsWidget::ModeChanged(FString Selection, ESelectInfo::Type SelectionType)
{
    RefreshResolutions();
    if (GetWorld() && GetWorld()->WorldType == EWorldType::PIE)
    {
        StatusText->SetText(LOCTEXT("PIE", "화면 설정 적용은 독립 실행(Standalone Game)이나 패키징한 게임에서 확인해 주세요."));
    }
}

void UCIDisplaySettingsWidget::ApplyDisplay()
{
    UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
    const int32 ResolutionIndex = ResolutionBox->GetSelectedIndex();
    const int32 ModeIndex = ModeBox->GetSelectedIndex();
    if (!Settings || bPendingConfirmation || !Resolutions.IsValidIndex(ResolutionIndex) ||
        ModeIndex < 0 || ModeIndex > 2 || !GetWorld() || GetWorld()->WorldType == EWorldType::PIE)
    {
        return;
    }

    PreviousResolution = Settings->GetScreenResolution();
    PreviousMode = static_cast<int32>(Settings->GetFullscreenMode());
    Settings->SetScreenResolution(Resolutions[ResolutionIndex]);
    Settings->SetFullscreenMode(static_cast<EWindowMode::Type>(ModeIndex));
    Settings->ApplyResolutionSettings(false);

    // 화면이 안 보이는 설정을 골라도 15초 뒤 원래대로 돌아옴
    bPendingConfirmation = true;
    ConfirmationDeadline = FPlatformTime::Seconds() + 15.0;
    ModeBox->SetIsEnabled(false);
    ResolutionBox->SetIsEnabled(false);
    ApplyButton->SetIsEnabled(false);
    ConfirmButton->SetVisibility(ESlateVisibility::Visible);
    RevertButton->SetVisibility(ESlateVisibility::Visible);
    GetWorld()->GetTimerManager().SetTimer(ConfirmationTimer, this, &ThisClass::UpdateConfirmation, 0.25f, true);
    UpdateConfirmation();
}

void UCIDisplaySettingsWidget::UpdateConfirmation()
{
    const int32 Seconds = FMath::CeilToInt(ConfirmationDeadline - FPlatformTime::Seconds());
    if (Seconds <= 0)
    {
        RevertDisplay();
        return;
    }
    StatusText->SetText(FText::Format(LOCTEXT("Countdown", "변경한 화면을 유지할까요? {0}초 뒤 이전 설정으로 돌아갑니다."), FText::AsNumber(Seconds)));
}

void UCIDisplaySettingsWidget::ConfirmDisplay()
{
    if (!bPendingConfirmation) return;
    if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
    {
        Settings->ConfirmVideoMode();
        Settings->SaveSettings();
    }
    bPendingConfirmation = false;
    GetWorld()->GetTimerManager().ClearTimer(ConfirmationTimer);
    RefreshSelection();
    StatusText->SetText(LOCTEXT("Saved", "화면 설정을 저장했습니다."));
}

void UCIDisplaySettingsWidget::RevertDisplay()
{
    if (!bPendingConfirmation) return;
    if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
    {
        Settings->SetScreenResolution(PreviousResolution);
        Settings->SetFullscreenMode(static_cast<EWindowMode::Type>(PreviousMode));
        Settings->ApplyResolutionSettings(false);
        Settings->ConfirmVideoMode();
        Settings->SaveSettings();
    }
    bPendingConfirmation = false;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(ConfirmationTimer);
    RefreshSelection();
}

void UCIDisplaySettingsWidget::NativeDestruct()
{
    // 확인하지 않고 메뉴를 닫거나 맵을 옮기면 이전 화면 설정으로 복구함
    RevertDisplay();
    Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
