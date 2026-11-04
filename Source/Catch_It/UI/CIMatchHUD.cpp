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

void ACIMatchHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // HUD 사라질 때 화면에 붙인 위젯도 제거함
    if (HUDWidget)
    {
        HUDWidget->RemoveFromParent();
    }
    Super::EndPlay(EndPlayReason);
}
