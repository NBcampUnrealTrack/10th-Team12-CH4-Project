#pragma once

#include "UI/CIMatchMenuWidget.h"
#include "UI/CIGameAudio.h"
#include "UI/CILanguageSubsystem.h"
#include "Components/ComboBoxString.h"

#include "Blueprint/WidgetTree.h"
#include "Catch_ItPlayerController.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "UI/CatchMainMenuWidget.h"
#include "UI/CIMatchHUD.h"
#include "UI/CIDisplaySettingsWidget.h"

#define LOCTEXT_NAMESPACE "CIMatchMenu"

namespace
{
    constexpr const TCHAR* MatchMenuAudioSection = TEXT("CatchIt.MenuAudio");
}

TSharedRef<SWidget> UCIMatchMenuWidget::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        SetIsFocusable(true);

        // 화면을 살짝 어둡게 하고 가운데에 메뉴를 띄움
        UBorder* Overlay = WidgetTree->ConstructWidget<UBorder>();
        Overlay->SetBrushColor(FLinearColor(0.015f, 0.019f, 0.026f, 0.68f));
        Overlay->SetHorizontalAlignment(HAlign_Center);
        Overlay->SetVerticalAlignment(VAlign_Center);
        WidgetTree->RootWidget = Overlay;

        USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
        Width->SetWidthOverride(460.0f);
        Overlay->SetContent(Width);

        UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
        Card->SetBrushColor(FLinearColor(0.04f, 0.055f, 0.078f, 0.98f));
        Card->SetPadding(FMargin(30.0f));
        Width->SetContent(Card);

        Panel = WidgetTree->ConstructWidget<UVerticalBox>();
        Card->SetContent(Panel);
    }
    return Super::RebuildWidget();
}

void UCIMatchMenuWidget::ShowPage(const FText& Title, const FText& Detail)
{
    Panel->ClearChildren();
    UTextBlock* Heading = WidgetTree->ConstructWidget<UTextBlock>();
    FSlateFontInfo Font = Heading->GetFont();
    Font.Size = 30;
    Heading->SetFont(Font);
    Heading->SetText(Title);
    Panel->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 14));

    if (!Detail.IsEmpty())
    {
        UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>();
        Caption->SetText(Detail);
        Caption->SetAutoWrapText(true);
        Panel->AddChildToVerticalBox(Caption)->SetPadding(FMargin(0, 0, 0, 14));
    }
}

UButton* UCIMatchMenuWidget::AddButton(const FText& Label)
{
    UButton* Button = WidgetTree->ConstructWidget<UButton>();
    UCIGameAudio::SetButtonClickSound(Button);
    Button->SetBackgroundColor(FLinearColor(0.21f, 0.34f, 0.50f));
    UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetText(Label);
    Button->SetContent(Text);
    Panel->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 4));
    return Button;
}

void UCIMatchMenuWidget::ShowMenu()
{
    bSubpage = false;
    bResult = false;
    ShowPage(LOCTEXT("MenuTitle", "경기 메뉴"), LOCTEXT("MatchLive", "메뉴가 열려 있는 동안에도 경기는 계속됩니다."));
    AddButton(LOCTEXT("Resume", "계속하기"))->OnClicked.AddDynamic(this, &ThisClass::Resume);
    AddButton(LOCTEXT("Settings", "설정"))->OnClicked.AddDynamic(this, &ThisClass::ShowSettings);
    AddButton(LOCTEXT("Forfeit", "게임 포기하기"))->OnClicked.AddDynamic(this, &ThisClass::ConfirmForfeit);
    SetKeyboardFocus();
}

void UCIMatchMenuWidget::ShowSettingsForMenu(UUserWidget* InReturnWidget)
{
    ReturnWidget = InReturnWidget;
    ShowSettings();
}

void UCIMatchMenuWidget::ShowSettings()
{
    bSubpage = true;
    ShowPage(LOCTEXT("SettingsTitle", "설정"), LOCTEXT("VolumeLabel", "전체 음량"));

    // 메인 메뉴에서 쓰는 설정을 같이 읽고 저장함
    float Volume = 0.8f;
    bool bMuted = false;
    GConfig->GetFloat(MatchMenuAudioSection, TEXT("MasterVolume"), Volume, GGameUserSettingsIni);
    GConfig->GetBool(MatchMenuAudioSection, TEXT("Muted"), bMuted, GGameUserSettingsIni);
    USlider* Slider = WidgetTree->ConstructWidget<USlider>();
    Slider->SetValue(FMath::Clamp(Volume, 0.f, 1.f));
    Slider->OnValueChanged.AddDynamic(this, &ThisClass::SaveVolume);
    Panel->AddChildToVerticalBox(Slider)->SetPadding(FMargin(0, 6));

    UCheckBox* Mute = WidgetTree->ConstructWidget<UCheckBox>();
    UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
    Label->SetText(LOCTEXT("Mute", "음소거"));
    Mute->SetContent(Label);
    Mute->SetIsChecked(bMuted);
    Mute->OnCheckStateChanged.AddDynamic(this, &ThisClass::SaveMute);
    Panel->AddChildToVerticalBox(Mute)->SetPadding(FMargin(0, 8));
    // 언어 이름은 어느 언어에서든 찾을 수 있도록 각 언어의 원래 표기를 사용함
    UTextBlock* LanguageLabel = WidgetTree->ConstructWidget<UTextBlock>();
    LanguageLabel->SetText(LOCTEXT("Language", "언어"));
    Panel->AddChildToVerticalBox(LanguageLabel)->SetPadding(FMargin(0, 10, 0, 4));
    UComboBoxString* Languages = WidgetTree->ConstructWidget<UComboBoxString>();
    Languages->AddOption(TEXT("English"));
    Languages->AddOption(TEXT("한국어"));
    if (UCILanguageSubsystem* Language = GetGameInstance()->GetSubsystem<UCILanguageSubsystem>())
        Languages->SetSelectedIndex(Language->GetLanguage() == TEXT("ko") ? 1 : 0);
    Languages->OnSelectionChanged.AddDynamic(this, &ThisClass::LanguageChanged);
    Panel->AddChildToVerticalBox(Languages);

    UCIDisplaySettingsWidget* DisplaySettings = CreateWidget<UCIDisplaySettingsWidget>(
        GetOwningPlayer(), UCIDisplaySettingsWidget::StaticClass());
    Panel->AddChildToVerticalBox(DisplaySettings);
    AddButton(LOCTEXT("Back", "돌아가기"))->OnClicked.AddDynamic(this, &ThisClass::ShowMenuFromButton);
    SetKeyboardFocus();
}

void UCIMatchMenuWidget::LanguageChanged(FString Selection, ESelectInfo::Type SelectionType)
{
    UCILanguageSubsystem* Language = GetGameInstance()->GetSubsystem<UCILanguageSubsystem>();
    if (!Language || !Language->SetLanguage(Selection == TEXT("한국어") ? TEXT("ko") : TEXT("en"))) return;
    // 콤보박스 이벤트가 끝난 뒤 설정창을 다시 만듦. 문자열로 된 화면 모드 목록도 같이 갱신됨
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]() { ShowSettings(); }));
}

void UCIMatchMenuWidget::ShowMenuFromButton()
{
    if (ReturnWidget.IsValid())
    {
        UUserWidget* Previous = ReturnWidget.Get();
        RemoveFromParent();
        Previous->SetKeyboardFocus();
        return;
    }
    ShowMenu();
}

void UCIMatchMenuWidget::SaveVolume(float Value)
{
    GConfig->SetFloat(MatchMenuAudioSection, TEXT("MasterVolume"), Value, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
    UCatchMainMenuWidget::ApplySavedAudioSettings(this);
}

void UCIMatchMenuWidget::SaveMute(bool bMuted)
{
    GConfig->SetBool(MatchMenuAudioSection, TEXT("Muted"), bMuted, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
    UCatchMainMenuWidget::ApplySavedAudioSettings(this);
}

void UCIMatchMenuWidget::ConfirmForfeit()
{
    bSubpage = true;
    ShowPage(LOCTEXT("ForfeitTitle", "게임을 포기할까요?"), LOCTEXT("ForfeitDetail", "포기하면 상대 플레이어가 승리합니다."));
    AddButton(LOCTEXT("Confirm", "포기하기"))->OnClicked.AddDynamic(this, &ThisClass::Forfeit);
    AddButton(LOCTEXT("Cancel", "취소"))->OnClicked.AddDynamic(this, &ThisClass::ShowMenuFromButton);
    SetKeyboardFocus();
}

void UCIMatchMenuWidget::Forfeit()
{
    // 호스트도 결과가 뜰 때까지 접속을 유지함
    if (ACatch_ItPlayerController* Controller = GetOwningPlayer<ACatch_ItPlayerController>())
    {
        Controller->ServerForfeitMatch();
    }
    ShowMenu();
}

void UCIMatchMenuWidget::ShowResult(bool bWon, const FText& Reason)
{
    bResult = true;
    ShowPage(bWon ? LOCTEXT("Victory", "승리") : LOCTEXT("Defeat", "패배"), Reason);
    AddButton(LOCTEXT("Leave", "메인 메뉴로 나가기"))->OnClicked.AddDynamic(this, &ThisClass::Leave);
    SetKeyboardFocus();
}

void UCIMatchMenuWidget::Leave()
{
    if (UGameInstance* Instance = GetGameInstance())
    {
        Instance->ReturnToMainMenu();
    }
}

ACIMatchHUD* UCIMatchMenuWidget::GetMatchHUD() const
{
    const APlayerController* Controller = GetOwningPlayer();
    return Controller ? Cast<ACIMatchHUD>(Controller->GetHUD()) : nullptr;
}

void UCIMatchMenuWidget::Resume()
{
    if (ACIMatchHUD* HUD = GetMatchHUD())
    {
        HUD->CloseMatchMenu();
    }
}

FReply UCIMatchMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape)
    {
        if (!bResult && !Event.IsRepeat())
        {
            if (bSubpage)
            {
                ShowMenuFromButton();
            }
            else
            {
                Resume();
            }
        }
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

#undef LOCTEXT_NAMESPACE
