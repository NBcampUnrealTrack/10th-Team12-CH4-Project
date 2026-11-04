#include "UI/CatchLobbyWidget.h"
#include "UI/CatchLobbyPlayerRowWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "State/CIPlayerState.h"
#include "State/CIGameStateBase.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace CatchLobbyWidgetPrivate
{
    const FLinearColor Cyan(.02f, .78f, .94f, 1);
    const FLinearColor Gold(.95f, .58f, .16f, 1);

    void StyleRoleCard(UBorder* Card, FLinearColor Fill, FLinearColor Outline)
    {
        Card->SetBrush(FSlateRoundedBoxBrush(Fill, 18.f, Outline, 1.5f));
        Card->SetBrushColor(FLinearColor::White);
    }
}

TSharedRef<SWidget> UCatchLobbyWidget::RebuildWidget()
{
    // The complete screen layout is authored in WBP_Lobby.

    // Add the overlay to the existing designer canvas without replacing its layout.
    CountdownText = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("CountdownText")));
    if (!CountdownText)
    {
        if (UCanvasPanel* Canvas = Cast<UCanvasPanel>(WidgetTree->FindWidget(TEXT("LobbyCanvas"))))
        {
            CountdownText = WidgetTree->ConstructWidget<UTextBlock>(
                UTextBlock::StaticClass(), TEXT("CountdownText"));
            UCanvasPanelSlot* CountdownSlot = Canvas->AddChildToCanvas(CountdownText);
            CountdownSlot->SetAnchors(FAnchors(.5f, .5f));
            CountdownSlot->SetAlignment(FVector2D(.5f, .5f));
            CountdownSlot->SetPosition(FVector2D::ZeroVector);
            CountdownSlot->SetAutoSize(true);
            CountdownSlot->SetZOrder(100);
        }
    }
    if (CountdownText)
    {
        FSlateFontInfo Font = CountdownText->GetFont();
        Font.Size = 128;
        Font.OutlineSettings.OutlineSize = 4;
        Font.OutlineSettings.OutlineColor = FLinearColor::Black;
        CountdownText->SetFont(Font);
        CountdownText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        CountdownText->SetJustification(ETextJustify::Center);
        CountdownText->SetVisibility(ESlateVisibility::Collapsed);
    }
    return Super::RebuildWidget();
}
void UCatchLobbyWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetIsFocusable(true);
    PlayerList = Cast<UVerticalBox>(GetWidgetFromName(TEXT("PlayerList")));
    PoliceButton = Cast<UButton>(GetWidgetFromName(TEXT("PoliceButton")));
    ThiefButton = Cast<UButton>(GetWidgetFromName(TEXT("ThiefButton")));
    PlayerCount = Cast<UTextBlock>(GetWidgetFromName(TEXT("PlayerCount")));
    StatusText = Cast<UTextBlock>(GetWidgetFromName(TEXT("ConnectionStatus")));
    PoliceLabel = Cast<UTextBlock>(GetWidgetFromName(TEXT("PoliceButtonLabel")));
    ThiefLabel = Cast<UTextBlock>(GetWidgetFromName(TEXT("ThiefButtonLabel")));
    PoliceCard = Cast<UBorder>(GetWidgetFromName(TEXT("PoliceCard")));
    ThiefCard = Cast<UBorder>(GetWidgetFromName(TEXT("ThiefCard")));

    if (PoliceButton)
    {
        PoliceButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectPolice);
    }

    if (ThiefButton)
    {
        ThiefButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectThief);
    }

    LastRoster.Empty();
    RefreshLobby();
    // Handles late PlayerState replication, names, joins and departures; rebuild only on changes.
    GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ThisClass::RefreshLobby, .25f, true);
}

void UCatchLobbyWidget::NativeDestruct()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimer);
    }

    if (PoliceButton)
    {
        PoliceButton->OnClicked.RemoveDynamic(this, &ThisClass::SelectPolice);
    }

    if (ThiefButton)
    {
        ThiefButton->OnClicked.RemoveDynamic(this, &ThisClass::SelectThief);
    }

    Super::NativeDestruct();
}

void UCatchLobbyWidget::SelectPolice()
{
    SelectRole(ECIPlayerRole::Police);
}

void UCatchLobbyWidget::SelectThief()
{
    SelectRole(ECIPlayerRole::Thief);
}

void UCatchLobbyWidget::SelectRole(ECIPlayerRole Role)
{
    APlayerController* PC = GetOwningPlayer();
    ACIPlayerState* PS = PC ? PC->GetPlayerState<ACIPlayerState>() : nullptr;
    if (!PS)
    {
        return;
    }

    // This RPC already exists in the project and validates the role on the server.
    PS->ServerSelectRole(Role);
}
void UCatchLobbyWidget::RefreshLobby()
{
    RefreshCountdown();
    APlayerController* PlayerController = GetOwningPlayer();
    ACIPlayerState* Self = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;
    AGameStateBase* GameState = GetWorld()->GetGameState();
    const bool bReady = IsValid(Self) && GameState;

    if (PoliceButton)
    {
        PoliceButton->SetIsEnabled(bReady);
    }

    if (ThiefButton)
    {
        ThiefButton->SetIsEnabled(bReady);
    }

    if (StatusText)
    {
        StatusText->SetText(FText::FromString(!bReady ? TEXT("플레이어 정보를 불러오는 중...") :
            GetWorld()->GetNetMode() == NM_Standalone ? TEXT("로컬 대기방 미리보기") : TEXT("서버 연결됨")));
    }

    if (!bReady || !PlayerList)
    {
        return;
    }

    TArray<APlayerState*> Players;
    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        if (IsValid(PlayerState) && !PlayerState->IsInactive())
        {
            Players.Add(PlayerState);
        }
    }

    Players.Sort([Self](const APlayerState& A, const APlayerState& B)
    {
        if (&A == &B) return false;
        if (&A == Self) return true;
        if (&B == Self) return false;
        return A.GetPlayerId() < B.GetPlayerId();
    });

    FString Signature;
    for (APlayerState* PlayerState : Players)
    {
        ACIPlayerState* CI = Cast<ACIPlayerState>(PlayerState);
        Signature += FString::Printf(TEXT("%s|%s|%d;"), *PlayerState->GetPathName(), *PlayerState->GetPlayerName(),
            CI ? static_cast<int32>(CI->PreferredRole) : 0);
    }

    Signature += FString::Printf(TEXT("self=%s"), *Self->GetPathName());
    if (LastRoster != Signature)
    {
        LastRoster = Signature;
        PlayerList->ClearChildren();

        for (APlayerState* PS : Players)
        {
            auto* Row = CreateWidget<UCatchLobbyPlayerRowWidget>(PlayerController);
            Row->SetPlayerInfo(PS, PS == Self);
            PlayerList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,0,0,14));
        }

        UE_LOG(LogTemp, Display, TEXT("[Lobby] Players=%d Self=%s Role=%d"), Players.Num(),
            *Self->GetPlayerName(), static_cast<int32>(Self->PreferredRole));
    }

    if (PlayerCount)
    {
        PlayerCount->SetText(FText::FromString(FString::Printf(TEXT("%d명 접속"), Players.Num())));
    }

    const bool bPolice = Self->PreferredRole == ECIPlayerRole::Police;
    const bool bThief = Self->PreferredRole == ECIPlayerRole::Thief;

    if (PoliceLabel)
    {
        PoliceLabel->SetText(FText::FromString(bPolice ? TEXT("선택됨") : TEXT("경찰 선택")));
    }

    if (ThiefLabel)
    {
        ThiefLabel->SetText(FText::FromString(bThief ? TEXT("선택됨") : TEXT("도둑 선택")));
    }

    if (PoliceCard)
    {
        CatchLobbyWidgetPrivate::StyleRoleCard(PoliceCard, FLinearColor(.015f, .04f, .07f, .98f),
            bPolice ? CatchLobbyWidgetPrivate::Cyan : FLinearColor(.10f, .22f, .30f, 1));
    }

    if (ThiefCard)
    {
        CatchLobbyWidgetPrivate::StyleRoleCard(ThiefCard, FLinearColor(.055f, .035f, .018f, .98f),
            bThief ? CatchLobbyWidgetPrivate::Gold : FLinearColor(.27f, .19f, .09f, 1));
    }

}

void UCatchLobbyWidget::RefreshCountdown()
{
    if (!CountdownText) return;

    const ACIGameStateBase* LobbyState = GetWorld()->GetGameState<ACIGameStateBase>();
    const double Remaining = LobbyState ? LobbyState->GetRemainingTime() : 0.0;
    if (!LobbyState || LobbyState->Phase != ECIMatchPhase::Countdown || Remaining <= 0.0)
    {
        CountdownText->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    const int32 Seconds = FMath::Clamp(FMath::CeilToInt(Remaining), 1, 10);
    CountdownText->SetText(FText::AsNumber(Seconds));
    // This overlay must not intercept the existing lobby buttons.
    CountdownText->SetVisibility(ESlateVisibility::HitTestInvisible);
}
