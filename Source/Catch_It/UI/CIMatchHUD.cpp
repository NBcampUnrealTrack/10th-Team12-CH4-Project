#include "UI/CIMatchHUD.h"

#include "Blueprint/UserWidget.h"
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
    PrimaryActorTick.TickInterval = 0.1f;

    static ConstructorHelpers::FClassFinder<UUserWidget> WidgetClass(
        TEXT("/Game/Chanho/UI/HUD/WBP_GameHUD"));
    HUDWidgetClass = WidgetClass.Class;
}

void ACIMatchHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    APlayerController* Controller = GetOwningPlayerController();
    if (!Controller || !Controller->IsLocalController())
    {
        return;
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
            RoleSwitcher = Cast<UWidgetSwitcher>(HUDWidget->GetWidgetFromName(TEXT("RoleSwitcher")));
            RemainingTimeText = Cast<UTextBlock>(HUDWidget->GetWidgetFromName(TEXT("Txt_RemainingTime")));
            HUDWidget->AddToPlayerScreen();
        }
    }

    // 역할 복제가 늦게 도착해도 상대 역할이나 디자이너 기본값을 표시하지 않는다.
    const ACIPlayerState* PlayerState = Controller->GetPlayerState<ACIPlayerState>();
    if (RoleSwitcher)
    {
        const ECIPlayerRole AssignedRole = PlayerState ? PlayerState->PlayerRole : ECIPlayerRole::None;
        const bool bAssigned = AssignedRole == ECIPlayerRole::Police || AssignedRole == ECIPlayerRole::Thief;
        RoleSwitcher->SetVisibility(bAssigned ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (bAssigned)
        {
            const int32 RoleIndex = AssignedRole == ECIPlayerRole::Police ? 0 : 1;
            if (RoleSwitcher->GetActiveWidgetIndex() != RoleIndex)
            {
                RoleSwitcher->SetActiveWidgetIndex(RoleIndex);
            }
        }
    }

    // 서버 종료 시각을 사용하는 팀의 GameState에서 남은 시간을 읽는다.
    const ACIGameStateBase* GameState = GetWorld()->GetGameState<ACIGameStateBase>();
    const bool bTimedPhase = GameState &&
        (GameState->Phase == ECIMatchPhase::Countdown ||
         GameState->Phase == ECIMatchPhase::Hiding ||
         GameState->Phase == ECIMatchPhase::Chasing);
    const int32 Seconds = bTimedPhase ? FMath::CeilToInt(GameState->GetRemainingTime()) : 0;
    if (RemainingTimeText && LastDisplayedSeconds != Seconds)
    {
        RemainingTimeText->SetText(FText::FromString(
            FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60)));
        LastDisplayedSeconds = Seconds;
    }
}

void ACIMatchHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (HUDWidget)
    {
        HUDWidget->RemoveFromParent();
    }
    Super::EndPlay(EndPlayReason);
}
