#include "UI/CatchMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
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

    // 위젯이 키보드 포커스를 받을 수 있도록 설정한다.
    SetIsFocusable(true);

    // 지정한 이름의 버튼을 찾아 클릭 이벤트에 함수를 연결한다.
    // AddUniqueDynamic은 동일한 이벤트의 중복 연결을 방지한다.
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

    // 방 만들기/찾기 관련 버튼 연결
    BIND("Btn_Host", Host);
    BIND("Btn_Find", Find);
    BIND("Btn_Create", Create);
    BIND("Btn_RefreshRooms", RefreshRooms);

    // 종료 확인 및 테스트 소리 버튼 연결
    BIND("Btn_QuitConfirmed", QuitConfirmed);
    BIND("Btn_PreviewSound", PreviewSound);

    // 각 하위 페이지의 돌아가기 버튼을 공통 Back 함수에 연결한다.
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

    // 이전에 저장한 전체 음량과 음소거 상태를 불러온다.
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

    // 설정 파일에 잘못된 값이 있어도 0~1 범위로 제한한다.
    MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);

    // 슬라이더에 저장된 음량을 표시하고 변경 이벤트를 연결한다.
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

    // 체크박스에 저장된 음소거 상태를 표시한다.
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

    // 불러온 사운드 설정을 적용하고 기본 메뉴를 표시한다.
    RefreshAudio();
    ShowMenuPage(0);
}

void UCatchMainMenuWidget::ShowMenuPage(int32 Page)
{
    // 존재하는 페이지 번호 범위로 제한한다.
    CurrentPage = FMath::Clamp(Page, 0, 7);

    if (UWidgetSwitcher* S = Cast<UWidgetSwitcher>(
        GetWidgetFromName(TEXT("PageSwitcher"))
    ))
    {
        S->SetActiveWidgetIndex(CurrentPage);

        // 0번은 기본 메뉴이므로 하위 페이지 패널을 숨긴다.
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
        TEXT("Btn_Host"),          // 1: 게임 시작
        TEXT("Btn_Back2"),         // 2: 게임 규칙
        TEXT("Slider_Master"),     // 3: 사운드 옵션
        TEXT("Btn_Back4"),         // 4: 크레딧
        TEXT("Btn_Back5"),         // 5: 종료 확인
        TEXT("Input_RoomName"),    // 6: 방 만들기
        TEXT("Btn_RefreshRooms")   // 7: 방 찾기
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
    // 방 만들기와 방 찾기 화면의 상태 메시지를 함께 갱신한다.
    for (const TCHAR* Name :
        { TEXT("Status_Host"), TEXT("Status_Find") })
    {
        if (UTextBlock* T = Cast<UTextBlock>(
            GetWidgetFromName(FName(Name))
        ))
        {
            T->SetText(Message);
        }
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
    ShowMenuPage(3);
}

void UCatchMainMenuWidget::Credits()
{
    ShowMenuPage(4);
}

void UCatchMainMenuWidget::QuitPrompt()
{
    // 바로 종료하지 않고 종료 확인 화면을 표시한다.
    ShowMenuPage(5);
}

void UCatchMainMenuWidget::Back()
{
    // 방 만들기/찾기에서는 게임 시작 화면으로 돌아간다.
    // 다른 하위 페이지에서는 기본 메뉴로 돌아간다.
    ShowMenuPage(CurrentPage >= 6 ? 1 : 0);
}

void UCatchMainMenuWidget::Host()
{
    // 이전 요청의 안내 메시지를 지운다.
    SetSessionStatus(FText::GetEmpty());

    ShowMenuPage(6);
}

void UCatchMainMenuWidget::Find()
{
    ShowMenuPage(7);

    // 화면을 열면서 방 목록 검색을 요청한다.
    RefreshRooms();
}

void UCatchMainMenuWidget::Create()
{
    const UEditableTextBox* Input =
        Cast<UEditableTextBox>(
            GetWidgetFromName(TEXT("Input_RoomName"))
        );

    // 입력창이 없으면 빈 문자열로 처리한다.
    // 입력값이 있으면 앞뒤 공백을 제거한다.
    FString Name = Input
        ? Input->GetText().ToString().TrimStartAndEnd()
        : FString();

    // 방 이름은 공백 제거 후 1~24자만 허용한다.
    if (Name.IsEmpty() || Name.Len() > 24)
    {
        SetSessionStatus(
            FText::FromString(
                TEXT("방 이름을 1~24자로 입력해 주세요.")
            )
        );

        return;
    }

    // 네트워크 담당 코드가 이벤트에 연결되어 있는지 확인한다.
    if (OnCreateRoomRequested.IsBound())
    {
        SetSessionStatus(
            FText::FromString(
                TEXT("방을 만들고 있습니다…")
            )
        );

        // 실제 방 생성 처리는 연결된 네트워크 코드가 담당한다.
        OnCreateRoomRequested.Broadcast(Name);
    }
    else
    {
        SetSessionStatus(
            FText::FromString(
                TEXT(
                    "온라인 방 만들기는 네트워크 시스템 연결 후 "
                    "사용할 수 있습니다."
                )
            )
        );
    }
}

void UCatchMainMenuWidget::RefreshRooms()
{
    if (OnFindRoomsRequested.IsBound())
    {
        SetSessionStatus(
            FText::FromString(
                TEXT("입장할 수 있는 방을 찾고 있습니다…")
            )
        );

        // 실제 방 검색 처리는 연결된 네트워크 코드가 담당한다.
        OnFindRoomsRequested.Broadcast();
    }
    else
    {
        SetSessionStatus(
            FText::FromString(
                TEXT(
                    "온라인 방 목록은 네트워크 시스템 연결 후 "
                    "표시됩니다."
                )
            )
        );
    }
}

void UCatchMainMenuWidget::QuitConfirmed()
{
    // 종료 확인 버튼을 눌렀을 때 게임 종료를 요청한다.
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
    // 현재 설정값을 GameUserSettings.ini에 기록한다.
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

    // 메모리에 기록한 설정을 실제 파일에 저장한다.
    GConfig->Flush(false, GGameUserSettingsIni);

    // 저장된 설정을 실제 오디오 출력에 적용한다.
    ApplySavedAudioSettings(this);

    // 화면의 음량 표시를 백분율로 갱신한다.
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

    // 유효한 월드와 오디오 디바이스가 있을 때만 적용한다.
    if (Context && Context->GetWorld())
    {
        if (FAudioDeviceHandle Device =
            Context->GetWorld()->GetAudioDevice())
        {
            // 음소거 상태에서는 저장된 음량과 관계없이 0을 적용한다.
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
    // 음량 확인용 효과음 에셋을 불러온다.
    if (USoundBase* Sound = LoadObject<USoundBase>(
        nullptr,
        TEXT(
            "/Game/Chanho/UI/Audio/"
            "S_UI_Preview.S_UI_Preview"
        )
    ))
    {
        // 위치에 영향을 받지 않는 UI용 2D 사운드로 재생한다.
        UGameplayStatics::PlaySound2D(this, Sound);
    }
}

FReply UCatchMainMenuWidget::NativeOnKeyDown(
    const FGeometry& Geometry,
    const FKeyEvent& Event
)
{
    // 위젯에 Escape 입력이 전달되면 이전 메뉴로 이동한다.
    if (Event.GetKey() == EKeys::Escape)
    {
        Back();

        return FReply::Handled();
    }
    // 그 외 키 입력은 부모 클래스의 기본 처리를 따른다.
    return Super::NativeOnKeyDown(Geometry, Event);
}