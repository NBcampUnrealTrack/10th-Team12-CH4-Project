#include "UI/CIMatchHUD.h"
#include "UI/CIVaultWindow.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "InputAction.h"
#include "UObject/UnrealType.h"

#include "Blueprint/UserWidget.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "UI/CIMatchMenuWidget.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "UObject/ConstructorHelpers.h"

ACIMatchHUD::ACIMatchHUD()
{
    PrimaryActorTick.bCanEverTick = true;
    // 역할이랑 남은 시간 0.1초마다 확인
    PrimaryActorTick.TickInterval = 0.1f;

    static ConstructorHelpers::FClassFinder<UUserWidget> WidgetClass(
        TEXT("/Game/Chanho/UI/HUD/WBP_GameHUD"));
    HUDWidgetClass = WidgetClass.Class;
    static ConstructorHelpers::FClassFinder<UUserWidget> PromptClass(
        TEXT("/Game/Chanho/UI/HUD/WBP_InteractionPrompt"));
    VaultPromptClass = PromptClass.Class;
}

void ACIMatchHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // 이 HUD는 내 화면에만 띄움
    APlayerController* Controller = GetOwningPlayerController();
    if (!Controller || !Controller->IsLocalController())
    {
        return;
    }

    // 로컬 플레이어 확인 후 위젯 생성은 한 번만 시도함
    if (!MenuInput)
    {
        // 기존 캐릭터 입력과 별개로 내 HUD에서 ESC만 받음
        MenuInput = NewObject<UInputComponent>(this);
        MenuInput->RegisterComponent();
        MenuInput->BindKey(EKeys::Escape, IE_Pressed, this, &ThisClass::OpenMatchMenu);
        Controller->PushInputComponent(MenuInput);
    }

    if (!bTriedCreateWidget)
    {
        bTriedCreateWidget = true;
        if (HUDWidgetClass)
        {
            HUDWidget = CreateWidget<UUserWidget>(Controller, HUDWidgetClass);
        }
        if (HUDWidget)
        {
            // 디자이너에서 붙인 이름으로 역할/시간 위젯 찾음
            RoleSwitcher = Cast<UWidgetSwitcher>(HUDWidget->GetWidgetFromName(TEXT("RoleSwitcher")));
            RemainingTimeText = Cast<UTextBlock>(HUDWidget->GetWidgetFromName(TEXT("Txt_RemainingTime")));
            HUDWidget->AddToPlayerScreen();
        }
    }

    UpdateVaultPrompt();

    // 역할이 아직 안 넘어왔으면 기본값이 보이지 않게 숨김
    const ACIPlayerState* PlayerState = Controller->GetPlayerState<ACIPlayerState>();
    if (RoleSwitcher)
    {
        const ECIPlayerRole AssignedRole = PlayerState ? PlayerState->PlayerRole : ECIPlayerRole::None;
        const bool bAssigned = AssignedRole == ECIPlayerRole::Police || AssignedRole == ECIPlayerRole::Thief;
        RoleSwitcher->SetVisibility(bAssigned ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (bAssigned)
        {
            // 스위처에서 경찰은 0번, 도둑은 1번
            const int32 RoleIndex = AssignedRole == ECIPlayerRole::Police ? 0 : 1;
            if (RoleSwitcher->GetActiveWidgetIndex() != RoleIndex)
            {
                RoleSwitcher->SetActiveWidgetIndex(RoleIndex);
            }
        }
    }

    // 서버 종료 시각 기준으로 GameState에서 남은 시간 읽음
    const ACIGameStateBase* GameState = GetWorld()->GetGameState<ACIGameStateBase>();
    // 승자와 내 역할이 모두 넘어온 뒤 결과창을 한 번만 띄움
    if (!bResultShown && GameState && GameState->Phase == ECIMatchPhase::MatchEnd &&
        PlayerState && PlayerState->PlayerRole != ECIPlayerRole::None &&
        GameState->WinnerRole != ECIPlayerRole::None && GameState->EndReason != ECIMatchEndReason::None &&
        ShowMatchOverlay())
    {
        const bool bWon = PlayerState->PlayerRole == GameState->WinnerRole;
        FText Reason;
        switch (GameState->EndReason)
        {
        case ECIMatchEndReason::Arrested: Reason = NSLOCTEXT("CIMatch", "Arrested", "도둑이 체포됐습니다."); break;
        case ECIMatchEndReason::Escaped: Reason = NSLOCTEXT("CIMatch", "Escaped", "도둑이 탈출했습니다."); break;
        case ECIMatchEndReason::TimeOver: Reason = NSLOCTEXT("CIMatch", "TimeOver", "제한 시간이 끝났습니다."); break;
        case ECIMatchEndReason::Disconnected: Reason = NSLOCTEXT("CIMatch", "Disconnected", "플레이어가 연결을 종료했습니다."); break;
        case ECIMatchEndReason::Forfeited: Reason = bWon
            ? NSLOCTEXT("CIMatch", "OpponentForfeit", "상대 플레이어가 포기했습니다.")
            : NSLOCTEXT("CIMatch", "SelfForfeit", "게임을 포기했습니다."); break;
        default: break;
        }
        bResultShown = true;
        MatchMenu->ShowResult(bWon, Reason);
    }

    const bool bTimedPhase = GameState &&
        (GameState->Phase == ECIMatchPhase::Countdown ||
         GameState->Phase == ECIMatchPhase::Hiding ||
         GameState->Phase == ECIMatchPhase::Chasing);
    // 남은 초는 올림. 타이머 안 쓰는 단계는 00:00
    const int32 Seconds = bTimedPhase ? FMath::CeilToInt(GameState->GetRemainingTime()) : 0;
    // 표시할 초가 바뀔 때만 글자 갱신
    if (RemainingTimeText && LastDisplayedSeconds != Seconds)
    {
        RemainingTimeText->SetText(FText::FromString(
            FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60)));
        LastDisplayedSeconds = Seconds;
    }
}

void ACIMatchHUD::UpdateVaultPrompt()
{
    if (VaultPrompt) VaultPrompt->SetVisibility(ESlateVisibility::Collapsed);

    APlayerController* Controller = GetOwningPlayerController();
    const ACIPlayerState* State = Controller ? Controller->GetPlayerState<ACIPlayerState>() : nullptr;
    ACharacter* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
    if (!State || State->PlayerRole != ECIPlayerRole::Thief || !Character ||
        MatchMenu || bResultShown || Controller->IsMoveInputIgnored()) return;

    // 팀원 캐릭터에 지정된 액션을 읽기만 함. 입력이나 넘기 동작은 여기서 실행하지 않음
    const FObjectProperty* ActionProperty = FindFProperty<FObjectProperty>(Character->GetClass(), TEXT("VaultAction"));
    const UInputAction* Action = ActionProperty
        ? Cast<UInputAction>(ActionProperty->GetObjectPropertyValue_InContainer(Character)) : nullptr;
    const ULocalPlayer* LocalPlayer = Controller->GetLocalPlayer();
    const UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer
        ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (!Action || !Input) return;

    // 키 이름을 고정하지 않고 현재 적용된 매핑에서 가져옴
    const TArray<FKey> Keys = Input->QueryKeysMappedToAction(Action);
    FKey DisplayKey;
    for (const FKey& Key : Keys)
    {
        if (Key.IsValid() && !Key.IsGamepadKey()) { DisplayKey = Key; break; }
    }
    if (!DisplayKey.IsValid()) return;

    // 허리 높이에서 앞쪽을 확인함. 중간에 다른 벽이 있으면 창문 안내가 뜨지 않음
    const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
    FVector Start = Character->GetActorLocation();
    Start.Z -= Capsule->GetScaledCapsuleHalfHeight() - 45.0f;
    FHitResult Hit;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(VaultHUD), false, Character);
    GetWorld()->SweepSingleByChannel(Hit, Start, Start + Character->GetActorForwardVector() * 175.0f,
        FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(20.0f), Params);
    const ACIVaultWindow* Window = Cast<ACIVaultWindow>(Hit.GetActor());
    if (!Window || FMath::Abs(FVector::DotProduct(Window->GetActorRightVector(), Hit.ImpactNormal)) < 0.65f) return;

    // 기존 창문의 착지 검사와 같이 반대편 공간이 막혔으면 안내도 숨김
    const FVector Across = Window->GetActorRightVector();
    const double Side = FVector::DotProduct(Character->GetActorLocation() - Window->GetActorLocation(), Across);
    FVector Destination = Window->GetActorLocation() + Across * (Side >= 0.0 ? -125.0 : 125.0);
    Destination.Z = Character->GetActorLocation().Z;
    if (GetWorld()->OverlapBlockingTestByProfile(Destination, Capsule->GetComponentQuat(),
        Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Params)) return;

    if (!VaultPrompt && VaultPromptClass)
    {
        VaultPrompt = CreateWidget<UUserWidget>(Controller, VaultPromptClass);
        if (VaultPrompt) VaultPrompt->AddToPlayerScreen(1);
    }
    if (!VaultPrompt) return;

    UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(VaultPrompt->GetWidgetFromName(TEXT("StateSwitcher")));
    UWidget* SearchState = VaultPrompt->GetWidgetFromName(TEXT("State_Search"));
    UTextBlock* KeyText = Cast<UTextBlock>(VaultPrompt->GetWidgetFromName(TEXT("Txt_Key_Search")));
    UTextBlock* ActionText = Cast<UTextBlock>(VaultPrompt->GetWidgetFromName(TEXT("Txt_Action_Search")));
    if (!Switcher || !SearchState || !KeyText || !ActionText) return;

    Switcher->SetActiveWidget(SearchState);
    // 한 글자용 키 영역에 긴 키 이름을 넣으면 겹쳐서 한 텍스트로 묶음
    KeyText->SetVisibility(ESlateVisibility::Collapsed);
    ActionText->SetAutoWrapText(false);
    ActionText->SetText(FText::Format(
        NSLOCTEXT("CIMatchHUD", "VaultPromptWithKey", "[{0}] 벽 넘기"), DisplayKey.GetDisplayName()));

    VaultPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void ACIMatchHUD::OpenMatchMenu()
{
    if (!bResultShown && !MatchMenu && ShowMatchOverlay())
    {
        MatchMenu->ShowMenu();
    }
}

bool ACIMatchHUD::ShowMatchOverlay()
{
    if (MatchMenu)
    {
        return true;
    }

    APlayerController* Controller = GetOwningPlayerController();
    MatchMenu = CreateWidget<UCIMatchMenuWidget>(Controller, UCIMatchMenuWidget::StaticClass());
    if (!MatchMenu || !MatchMenu->AddToPlayerScreen(50))
    {
        MatchMenu = nullptr;
        return false;
    }

    // 일시정지 없이 내 입력만 메뉴로 넘김
    bPreviousCursor = Controller->bShowMouseCursor;
    Controller->bShowMouseCursor = true;
    Controller->SetIgnoreMoveInput(true);
    Controller->SetIgnoreLookInput(true);
    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(MatchMenu->TakeWidget());
    Controller->SetInputMode(InputMode);
    return true;
}

void ACIMatchHUD::CloseMatchMenu()
{
    if (!MatchMenu || bResultShown)
    {
        return;
    }

    MatchMenu->RemoveFromParent();
    MatchMenu = nullptr;
    if (APlayerController* Controller = GetOwningPlayerController())
    {
        Controller->SetIgnoreMoveInput(false);
        Controller->SetIgnoreLookInput(false);
        Controller->bShowMouseCursor = bPreviousCursor;
        Controller->SetInputMode(FInputModeGameOnly());
    }
}

void ACIMatchHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // HUD 사라질 때 화면에 붙인 위젯도 제거함
    if (HUDWidget)
    {
        HUDWidget->RemoveFromParent();
    }
    if (VaultPrompt)
    {
        VaultPrompt->RemoveFromParent();
        VaultPrompt = nullptr;
    }
    bResultShown = false;
    CloseMatchMenu();
    if (APlayerController* Controller = GetOwningPlayerController(); Controller && MenuInput)
    {
        Controller->PopInputComponent(MenuInput);
    }
    Super::EndPlay(EndPlayReason);
}
