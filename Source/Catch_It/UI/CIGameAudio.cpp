#include "UI/CIGameAudio.h"
#include "Interaction/CIItemTypes.h"
#include "UI/CatchMainMenuWidget.h"
#include "Components/Button.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "State/CIGameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"

UCIGameAudio::UCIGameAudio()
{
    // 사용음도 하드 참조로 보관해서 패키징할 때 빠지지 않게 함
    static ConstructorHelpers::FObjectFinder<USoundBase> Swing(TEXT("/Game/Chanho/UI/Audio/S_BatonSwing.S_BatonSwing"));
    BatonSwingSound = Swing.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> Hit(TEXT("/Game/Chanho/UI/Audio/S_HitCute.S_HitCute"));
    HitCuteSound = Hit.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> DrinkUse(TEXT("/Game/Chanho/UI/Audio/S_UseEnergyDrink.S_UseEnergyDrink"));
    DrinkUseSound = DrinkUse.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> DetectorUse(TEXT("/Game/Chanho/UI/Audio/S_UseDetector.S_UseDetector"));
    DetectorUseSound = DetectorUse.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> TrapUse(TEXT("/Game/Chanho/UI/Audio/S_UseTrap.S_UseTrap"));
    TrapUseSound = TrapUse.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> TaserUse(TEXT("/Game/Chanho/UI/Audio/S_UseTaser.S_UseTaser"));
    TaserUseSound = TaserUse.Object;

    // 기본 객체를 만들 때 에셋을 찾아 보관함. 재생할 때마다 파일을 다시 찾지 않음
    static ConstructorHelpers::FObjectFinder<USoundBase> Click(TEXT("/Game/Chanho/UI/Audio/S_UI_Click.S_UI_Click"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Item(TEXT("/Game/Chanho/UI/Audio/S_ItemAcquire.S_ItemAcquire"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Key(TEXT("/Game/Chanho/UI/Audio/S_KeyAcquire.S_KeyAcquire"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Search(TEXT("/Game/Chanho/UI/Audio/S_SearchDrawer.S_SearchDrawer"));
    static ConstructorHelpers::FObjectFinder<USoundBase> DoorOpen(TEXT("/Game/Chanho/UI/Audio/S_DoorOpen.S_DoorOpen"));
    static ConstructorHelpers::FObjectFinder<USoundBase> DoorClose(TEXT("/Game/Chanho/UI/Audio/S_DoorClose.S_DoorClose"));
    DoorOpenSound = DoorOpen.Object;
    DoorCloseSound = DoorClose.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> MenuMusic(TEXT("/Game/Chanho/UI/Audio/S_MenuBGM.S_MenuBGM"));
    MenuMusicSound = MenuMusic.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> Blackout(TEXT("/Game/Chanho/UI/Audio/S_Blackout.S_Blackout"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ChaseStart(TEXT("/Game/Chanho/UI/Audio/S_ChaseStart.S_ChaseStart"));
    BlackoutSound = Blackout.Object;
    ChaseStartSound = ChaseStart.Object;
    ClickSound = Click.Object;
    ItemSound = Item.Object;
    KeySound = Key.Object;
    SearchSound = Search.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> Hide(TEXT("/Game/Chanho/UI/Audio/S_Hide.S_Hide"));
    HideSound = Hide.Object;
    // 은신음은 1m 안에서 그대로 들리고 5m까지 줄어듦. 수색음보다 짧은 거리임
    HideAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("HideAttenuation"));
    HideAttenuation->Attenuation.bAttenuate = true;
    HideAttenuation->Attenuation.bSpatialize = true;
    HideAttenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
    HideAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
    HideAttenuation->Attenuation.AttenuationShapeExtents = FVector(100.f);
    HideAttenuation->Attenuation.FalloffDistance = 400.f;
    for (int32 Index = 1; Index <= 3; ++Index)
    {
        const FString Path = FString::Printf(TEXT("/Game/Chanho/UI/Audio/S_Footstep_%02d.S_Footstep_%02d"), Index, Index);
        ConstructorHelpers::FObjectFinder<USoundBase> Step(*Path);
        FootstepSounds.Add(Step.Object);
    }
    // 발소리는 가까운 추격 단서로만 들리게 8m 범위로 둠
    FootstepAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("FootstepAttenuation"));
    FootstepAttenuation->Attenuation.bAttenuate = true;
    FootstepAttenuation->Attenuation.bSpatialize = true;
    FootstepAttenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
    FootstepAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
    FootstepAttenuation->Attenuation.AttenuationShapeExtents = FVector(80.f);
    FootstepAttenuation->Attenuation.FalloffDistance = 720.f;

    // 서랍 근처 1m는 그대로 들리고, 이후 줄어들어서 10m 밖에서는 들리지 않음
    SearchAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("SearchAttenuation"));
    SearchAttenuation->Attenuation.bAttenuate = true;
    SearchAttenuation->Attenuation.bSpatialize = true;
    SearchAttenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
    SearchAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
    SearchAttenuation->Attenuation.AttenuationShapeExtents = FVector(100.f);
    SearchAttenuation->Attenuation.FalloffDistance = 900.f;
}

void UCIGameAudio::SetButtonClickSound(UButton* Button)
{
    if (!Button) return;
    FButtonStyle Style = Button->GetStyle();
    FSlateSound Click;
    Click.SetResourceObject(GetDefault<UCIGameAudio>()->ClickSound);
    // 클릭 이벤트 대신 버튼 스타일에 넣어서 기존 버튼 동작과 함께 재생되게 함
    Style.SetPressedSound(Click);
    Button->SetStyle(Style);
}

void UCIGameAudio::PlayItemAcquired(UObject* Context)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    UGameplayStatics::PlaySound2D(Context, GetDefault<UCIGameAudio>()->ItemSound);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Item acquired"));
}

void UCIGameAudio::PlayKeyAcquired(UObject* Context)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    UGameplayStatics::PlaySound2D(Context, GetDefault<UCIGameAudio>()->KeySound);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Key acquired"));
}

void UCIGameAudio::PlaySearchAtLocation(UObject* Context, const FVector& Location)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    const UCIGameAudio* Audio = GetDefault<UCIGameAudio>();
    // 소리 크기는 SoundWave 에셋에서 조절하고, 여기서는 위치와 거리 설정을 넘김
    UGameplayStatics::PlaySoundAtLocation(Context, Audio->SearchSound, Location,
        FRotator::ZeroRotator, 1.f, 1.f, 0.f, Audio->SearchAttenuation);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Search at %s"), *Location.ToCompactString());
}

void UCIGameAudio::PlayFootstepAtLocation(UObject* Context, const FVector& Location, int32 SampleIndex, float Pitch)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    const UCIGameAudio* Audio = GetDefault<UCIGameAudio>();
    // 에셋이 없거나 잘못된 번호가 들어오면 이번 발소리만 건너뜀
    if (!Audio->FootstepSounds.IsValidIndex(SampleIndex) || !Audio->FootstepSounds[SampleIndex]) return;
    UGameplayStatics::PlaySoundAtLocation(Context, Audio->FootstepSounds[SampleIndex], Location,
        FRotator::ZeroRotator, 1.f, Pitch, 0.f, Audio->FootstepAttenuation);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Footstep actor=%s sample=%d"), *Context->GetName(), SampleIndex);
}

void UCIGameAudio::PlayDoorAtLocation(UObject* Context, const FVector& Location, bool bOpening)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    const UCIGameAudio* Audio = GetDefault<UCIGameAudio>();
    // 열림/닫힘에 맞는 소리를 고르고 수색음과 같은 10m 거리 설정을 사용함
    UGameplayStatics::PlaySoundAtLocation(Context, bOpening ? Audio->DoorOpenSound : Audio->DoorCloseSound,
        Location, FRotator::ZeroRotator, 1.f, 1.f, 0.f, Audio->SearchAttenuation);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Door %s actor=%s"), bOpening ? TEXT("open") : TEXT("close"), *Context->GetName());
}

UAudioComponent* UCIGameAudio::StartMenuMusic(UObject* Context)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return nullptr;
    USoundBase* Music = GetDefault<UCIGameAudio>()->MenuMusicSound;
    if (!Music) return nullptr;
    // 위치에 영향받지 않는 2D 음악임. 맵 이동 후에는 남지 않게 설정함
    // 기본 음량을 0으로 두면 페이드인 후에도 무음임. 생성만 한 뒤 FadeIn으로 재생을 시작함
    UAudioComponent* Component = UGameplayStatics::CreateSound2D(Context, Music, 1.f, 1.f, 0.f, nullptr, false, true);
    if (Component)
    {
        // 에셋 음량은 0.25로 낮춰 둠. 메뉴가 열릴 때 서서히 들리게 함
        Component->FadeIn(.7f, 1.f);
        UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Menu music started"));
    }
    return Component;
}

void UCIGameAudio::PlayBlackout(UObject* Context)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    UGameplayStatics::PlaySound2D(Context, GetDefault<UCIGameAudio>()->BlackoutSound);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Blackout"));
}

void UCIGameAudio::PlayChaseStarted(UObject* Context)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    UGameplayStatics::PlaySound2D(Context, GetDefault<UCIGameAudio>()->ChaseStartSound);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Chase started"));
}

void UCIGameAudio::PlayHideAtLocation(UObject* Context, const FVector& Location)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    const UCIGameAudio* Audio = GetDefault<UCIGameAudio>();
    UGameplayStatics::PlaySoundAtLocation(Context, Audio->HideSound, Location,
        FRotator::ZeroRotator, 1.f, 1.f, 0.f, Audio->HideAttenuation);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Hide actor=%s"), *Context->GetName());
}

void UCIGameAudio::PlayItemUsed(UObject* Context, EItemType Item)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    const UCIGameAudio* Audio = GetDefault<UCIGameAudio>();
    USoundBase* Sound = nullptr;
    switch (Item)
    {
    case EItemType::EnergyDrink: Sound = Audio->DrinkUseSound; break;
    case EItemType::Detector: Sound = Audio->DetectorUseSound; break;
    case EItemType::Trap: Sound = Audio->TrapUseSound; break;
    case EItemType::Taser: Sound = Audio->TaserUseSound; break;
    default: return;
    }
    if (!Sound) return;
    // 상대 플레이어에게 위치를 알려주는 효과는 추가하지 않고 사용 확인음만 재생함
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    UGameplayStatics::PlaySound2D(Context, Sound);
    UE_LOG(LogTemp, Verbose, TEXT("[GameAudio] Item used type=%d"), static_cast<int32>(Item));
}

void UCIGameAudio::PlayBatonSwingAtLocation(UObject* Context, const FVector& Location)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    // 경찰 투입 전에는 로컬 공격 연출이 호출돼도 소리는 안 나게 함
    const ACIGameStateBase* State = Context->GetWorld()->GetGameState<ACIGameStateBase>();
    if (!State || State->Phase != ECIMatchPhase::Chasing) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    const UCIGameAudio* Audio = GetDefault<UCIGameAudio>();
    // 기존 공격 연출이 소유자 중복을 막아주므로 여기서는 소리만 재생함
    UGameplayStatics::PlaySoundAtLocation(Context, Audio->BatonSwingSound, Location,
        FRotator::ZeroRotator, 1.f, 1.f, 0.f, Audio->SearchAttenuation);
}

void UCIGameAudio::PlayHitAtLocation(UObject* Context, const FVector& Location)
{
    if (!Context || !Context->GetWorld() || Context->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    UCatchMainMenuWidget::ApplySavedAudioSettings(Context);
    const UCIGameAudio* Audio = GetDefault<UCIGameAudio>();
    // 피격 애니메이션과 분리해서 마지막 타격에도 한 번 들리게 함
    UGameplayStatics::PlaySoundAtLocation(Context, Audio->HitCuteSound, Location,
        FRotator::ZeroRotator, 1.f, 1.f, 0.f, Audio->SearchAttenuation);
}
