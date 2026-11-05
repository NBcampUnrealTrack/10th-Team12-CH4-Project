#include "UI/CIMatchHUD.h"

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
    bResultShown = false;
    CloseMatchMenu();
    if (APlayerController* Controller = GetOwningPlayerController(); Controller && MenuInput)
    {
        Controller->PopInputComponent(MenuInput);
    }
    Super::EndPlay(EndPlayReason);
}
