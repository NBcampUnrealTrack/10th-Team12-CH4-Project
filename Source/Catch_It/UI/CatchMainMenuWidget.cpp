#include "UI/CatchMainMenuWidget.h"
#include "UI/CIGameAudio.h"
#include "UI/CIMatchMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScrollBox.h"
#include "Components/AudioComponent.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "AudioDevice.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "InputCoreTypes.h"

namespace
{
    // GameUserSettings.ini에서 사용할 사운드 설정 섹션 이름
    constexpr const TCHAR* AudioSection = TEXT("CatchIt.MenuAudio");
}

void UCatchMainMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // 위젯이 키보드 포커스를 받을 수 있도록 설정함
    SetIsFocusable(true);

    // 지정한 이름의 버튼을 찾아 클릭 이벤트에 함수를 연결함
    // AddUniqueDynamic은 동일한 이벤트의 중복 연결을 막음
#define BIND(Name, Handler) \
    if (UButton* B = Cast<UButton>(GetWidgetFromName(TEXT(Name)))) \
    { \
        B->OnClicked.AddUniqueDynamic( \
            this, \
            &UCatchMainMenuWidget::Handler \
        ); \
    }

    // 기본 메뉴 버튼 연결
    BIND("Btn_Play", Play);
    BIND("Btn_Rules", Rules);
    BIND("Btn_Options", Options);
    BIND("Btn_Credits", Credits);
    BIND("Btn_Quit", QuitPrompt);

    // 서버 접속 버튼 연결
    BIND("Btn_Connection", Connection);

    // 종료 확인 및 테스트 소리 버튼 연결
    BIND("Btn_QuitConfirmed", QuitConfirmed);
    BIND("Btn_PreviewSound", PreviewSound);

    // 각 하위 페이지의 돌아가기 버튼을 공통 Back 함수에 연결함
    for (int32 I = 1; I <= 7; ++I)
    {
        const FName ButtonName(
            *FString::Printf(TEXT("Btn_Back%d"), I)
        );

        if (UButton* B = Cast<UButton>(GetWidgetFromName(ButtonName)))
        {
            B->OnClicked.AddUniqueDynamic(
                this,
                &UCatchMainMenuWidget::Back
            );
        }
    }

#undef BIND

    // 기존 위젯의 모든 메뉴 버튼에 같은 클릭음을 적용함
    WidgetTree->ForEachWidget([](UWidget* Widget)
    {
        UCIGameAudio::SetButtonClickSound(Cast<UButton>(Widget));
    });

    // 이전에 저장한 전체 음량과 음소거 상태를 불러옴
    GConfig->GetFloat(
        AudioSection,
        TEXT("MasterVolume"),
        MasterVolume,
        GGameUserSettingsIni
    );

    GConfig->GetBool(
        AudioSection,
        TEXT("Muted"),
        bMuted,
        GGameUserSettingsIni
    );

    // 설정 파일에 잘못된 값이 있어도 0~1 범위로 제한함
    MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);

    // 슬라이더에 저장된 음량을 표시하고 변경 이벤트를 연결함
    if (USlider* S = Cast<USlider>(
        GetWidgetFromName(TEXT("Slider_Master"))
    ))
    {
        S->SetValue(MasterVolume);

        S->OnValueChanged.AddUniqueDynamic(
            this,
            &UCatchMainMenuWidget::VolumeChanged
        );
    }

    // 체크박스에 저장된 음소거 상태를 표시함
    if (UCheckBox* C = Cast<UCheckBox>(
        GetWidgetFromName(TEXT("Check_Mute"))
    ))
    {
        C->SetIsChecked(bMuted);

        C->OnCheckStateChanged.AddUniqueDynamic(
            this,
            &UCatchMainMenuWidget::MuteChanged
        );
    }

    // 불러온 사운드 설정을 적용하고 기본 메뉴를 표시함
    RefreshAudio();
    // 같은 위젯이 다시 구성돼도 음악을 겹쳐서 틀지 않음
    if (!IsValid(MenuMusic) || !MenuMusic->IsPlaying())
        MenuMusic = UCIGameAudio::StartMenuMusic(this);

    // 무료 BGM의 곡명/작곡가/출처/라이선스를 기존 크레딧에 덧붙임
    if (UTextBlock* Credit = Cast<UTextBlock>(GetWidgetFromName(TEXT("Credits_Assets"))))
    {
        FString Existing = Credit->GetText().ToString();
        // 실제 출처를 넣었으니 임시 안내 문장은 빼고 돌아가기 버튼 공간을 남김
        Existing.ReplaceInline(TEXT("추가 사용 에셋과 라이선스는 도입 시 갱신합니다."), TEXT(""));
        Existing.TrimEndInline();
        if (!Existing.Contains(TEXT("Sneaky Adventure")))
            Credit->SetText(FText::FromString(Existing + TEXT("\n\n메뉴 음악: Sneaky Adventure\nKevin MacLeod (incompetech.com) · CC BY 4.0\nhttps://creativecommons.org/licenses/by/4.0/")));
        // 피격 음성은 저작자 표시가 필요한 무료 음원이라 게임 안에도 출처를 남김
        if (!Credit->GetText().ToString().Contains(TEXT("Lemonjolly")))
            Credit->SetText(FText::FromString(Credit->GetText().ToString() + TEXT("\n\n피격 음성: Hurt3 - Heeh! / Lemonjolly\nCC BY 4.0 · 길이·음높이·음량 조정\nfreesound.org/s/273920/\nhttps://creativecommons.org/licenses/by/4.0/")));
        FSlateFontInfo Font = Credit->GetFont();
        Font.Size = 16;
        Credit->SetFont(Font);
        Credit->SetAutoWrapText(true);

        // 출처가 길어져도 돌아가기 버튼을 덮지 않도록 글 영역만 스크롤함
        UCanvasPanel* Panel = Cast<UCanvasPanel>(Credit->GetParent());
        UCanvasPanelSlot* CreditSlot = Cast<UCanvasPanelSlot>(Credit->Slot);
        UWidget* BackButton = GetWidgetFromName(TEXT("Btn_Back4"));
        UCanvasPanelSlot* BackSlot = BackButton ? Cast<UCanvasPanelSlot>(BackButton->Slot) : nullptr;
        if (Panel && CreditSlot && BackSlot && BackButton->GetParent() == Panel)
        {
            const FAnchorData Layout = CreditSlot->GetLayout();
            const int32 ZOrder = CreditSlot->GetZOrder();
            const FVector2D Position = CreditSlot->GetPosition();
            const FVector2D Size = CreditSlot->GetSize();
            const float Height = FMath::Max(1.0f, BackSlot->GetPosition().Y - Position.Y - 24.0f);

            UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Credits_AssetScroll"));
            Scroll->SetAllowOverscroll(false);
            Scroll->SetClipping(EWidgetClipping::ClipToBoundsAlways);
            Credit->RemoveFromParent();
            UCanvasPanelSlot* ScrollSlot = Panel->AddChildToCanvas(Scroll);
            ScrollSlot->SetLayout(Layout);
            ScrollSlot->SetAutoSize(false);
            ScrollSlot->SetSize(FVector2D(Size.X, Height));
            ScrollSlot->SetZOrder(ZOrder);
            Scroll->AddChild(Credit);
        }

    }
    ShowMenuPage(0);
}

void UCatchMainMenuWidget::ShowMenuPage(int32 Page)
{
    // 존재하는 페이지 번호 범위로 제한함
    CurrentPage = FMath::Clamp(Page, 0, 7);

    if (UWidgetSwitcher* S = Cast<UWidgetSwitcher>(
        GetWidgetFromName(TEXT("PageSwitcher"))
    ))
    {
        S->SetActiveWidgetIndex(CurrentPage);

        // 0번은 기본 메뉴이므로 하위 페이지 패널을 숨김
        S->SetVisibility(
            CurrentPage == 0
            ? ESlateVisibility::Collapsed
            : ESlateVisibility::Visible
        );
    }

    // 페이지별로 키보드 포커스를 받을 주요 위젯 이름
    const TCHAR* FocusNames[] =
    {
        TEXT("Btn_Play"),          // 0: 기본 메뉴
        TEXT("Btn_Back2"),         // 2: 게임 규칙
        TEXT("Slider_Master"),     // 3: 사운드 옵션
        TEXT("Btn_Back4"),         // 4: 크레딧
        TEXT("Btn_Back5"),         // 5: 종료 확인
        TEXT("Input_ServerIP"),    // 6: 서버 접속하기
    };

    if (UWidget* W = GetWidgetFromName(
        FName(FocusNames[CurrentPage])
    ))
    {
        W->SetKeyboardFocus();
    }
}

void UCatchMainMenuWidget::SetSessionStatus(const FText& Message)
{
    // 서버 접속하기 화면의 상태 메시지를 갱신함
    if (UTextBlock* T = Cast<UTextBlock>(
        GetWidgetFromName(FName(TEXT("Status_Host")))
    ))
    {
        T->SetText(Message);
    }
}

void UCatchMainMenuWidget::Play()
{
    // 방 만들기/방 찾기 선택 화면
    ShowMenuPage(1);
}

void UCatchMainMenuWidget::Rules()
{
    ShowMenuPage(2);
}

void UCatchMainMenuWidget::Options()
{
    if (SettingsOverlay && SettingsOverlay->IsInViewport()) return;
    UCIMatchMenuWidget* Settings = CreateWidget<UCIMatchMenuWidget>(GetOwningPlayer(), UCIMatchMenuWidget::StaticClass());
    if (!Settings) return;
    SettingsOverlay = Settings;
    // 메인 메뉴와 같은 뷰포트 레이어에 올려서 배경 뒤로 가려지지 않게 함
    Settings->AddToViewport(50);
    Settings->ShowSettingsForMenu(this);
}

void UCatchMainMenuWidget::NativeDestruct()
{
    // 게임이나 로비로 넘어갈 때 메뉴 음악이 계속 들리지 않게 즉시 멈춤
    if (IsValid(MenuMusic)) MenuMusic->Stop();
    MenuMusic = nullptr;
    if (SettingsOverlay) SettingsOverlay->RemoveFromParent();
    SettingsOverlay = nullptr;
    Super::NativeDestruct();
}

void UCatchMainMenuWidget::Credits()
{
    ShowMenuPage(4);
}

void UCatchMainMenuWidget::QuitPrompt()
{
    // 바로 종료하지 않고 종료 확인 화면을 표시함
    ShowMenuPage(5);
}

void UCatchMainMenuWidget::Back()
{
    // 방 만들기/찾기에서는 게임 시작 화면으로 돌아감
    // 다른 하위 페이지에서는 기본 메뉴로 돌아감
    ShowMenuPage(CurrentPage >= 6 ? 1 : 0);
}

void UCatchMainMenuWidget::Connection()
{
    const UEditableTextBox* InputServerIP =
        Cast<UEditableTextBox>(
            GetWidgetFromName(TEXT("Input_ServerIP"))
        );

    // 입력창이 없으면 빈 문자열로 처리함
    // 입력값이 있으면 앞뒤 공백을 제거함
    FString ServerAddress = InputServerIP->GetText().ToString().TrimStartAndEnd();

    // 방 이름은 공백 제거 후 1~24자만 허용함
    if (ServerAddress.IsEmpty())
    {
        SetSessionStatus(
            FText::FromString(
                TEXT("서버 IP를 다시 입력해 주세요.")
            )
        );

        return;
    }

    // 네트워크 담당 코드가 이벤트에 연결되어 있는지 확인함
    if (OnServerConnectionRequested.IsBound())
    {
        SetSessionStatus(
            FText::FromString(
                TEXT("입력하신 IP로 접속을 시도 합니다.")
            )
        );

        // PlayerController에게 입력한 IP주소를 전달
        OnServerConnectionRequested.Broadcast(ServerAddress);
    }
    else
    {
        SetSessionStatus(
            FText::FromString(
                TEXT(
                    "서버 접속하기는 네트워크 시스템 연결 후 "
                    "사용할 수 있습니다."
                )
            )
        );
    }
}

void UCatchMainMenuWidget::QuitConfirmed()
{
    // 종료 확인 버튼을 눌렀을 때 게임 종료를 요청함
    UKismetSystemLibrary::QuitGame(
        this,
        GetOwningPlayer(),
        EQuitPreference::Quit,
        false
    );
}

void UCatchMainMenuWidget::VolumeChanged(float Value)
{
    MasterVolume = FMath::Clamp(Value, 0.f, 1.f);

    RefreshAudio();
}

void UCatchMainMenuWidget::MuteChanged(bool Value)
{
    bMuted = Value;

    RefreshAudio();
}

void UCatchMainMenuWidget::RefreshAudio()
{
    // 현재 설정값을 GameUserSettings.ini에 기록함
    GConfig->SetFloat(
        AudioSection,
        TEXT("MasterVolume"),
        MasterVolume,
        GGameUserSettingsIni
    );
    GConfig->SetBool(
        AudioSection,
        TEXT("Muted"),
        bMuted,
        GGameUserSettingsIni
    );

    // 메모리에 기록한 설정을 실제 파일에 저장함
    GConfig->Flush(false, GGameUserSettingsIni);

    // 저장된 설정을 실제 오디오 출력에 적용함
    ApplySavedAudioSettings(this);

    // 화면의 음량 표시를 백분율로 갱신함
    if (UTextBlock* T = Cast<UTextBlock>(
        GetWidgetFromName(TEXT("Text_Volume"))
    ))
    {
        T->SetText(FText::AsPercent(MasterVolume));
    }
}

void UCatchMainMenuWidget::ApplySavedAudioSettings(UObject* Context)
{
    // 저장된 설정이 없을 때 사용할 기본값
    float Volume = 0.8f;
    bool Muted = false;

    GConfig->GetFloat(
        AudioSection,
        TEXT("MasterVolume"),
        Volume,
        GGameUserSettingsIni
    );
    GConfig->GetBool(
        AudioSection,
        TEXT("Muted"),
        Muted,
        GGameUserSettingsIni
    );

    // 유효한 월드와 오디오 디바이스가 있을 때만 적용함
    if (Context && Context->GetWorld())
    {
        if (FAudioDeviceHandle Device =
            Context->GetWorld()->GetAudioDevice())
        {
            // 음소거 상태에서는 저장된 음량과 관계없이 0을 적용함
            Device->SetTransientPrimaryVolume(
                Muted
                ? 0.f
                : FMath::Clamp(Volume, 0.f, 1.f)
            );
        }
    }
}

void UCatchMainMenuWidget::PreviewSound()
{
    // 음량 확인용 효과음 에셋을 불러옴
    if (USoundBase* Sound = LoadObject<USoundBase>(
        nullptr,
        TEXT(
            "/Game/Chanho/UI/Audio/"
            "S_UI_Preview.S_UI_Preview"
        )
    ))
    {
        // 위치에 영향을 받지 않는 UI용 2D 사운드로 재생함
        UGameplayStatics::PlaySound2D(this, Sound);
    }
}

FReply UCatchMainMenuWidget::NativeOnKeyDown(
    const FGeometry& Geometry,
    const FKeyEvent& Event
)
{
    // 위젯에 Escape 입력이 전달되면 이전 메뉴로 이동함
    if (Event.GetKey() == EKeys::Escape)
    {
        Back();

        return FReply::Handled();
    }
    // 그 외 키 입력은 부모 클래스의 기본 처리를 따름
    return Super::NativeOnKeyDown(Geometry, Event);
}
