#include "UI/CatchLobbyPlayerRowWidget.h"
#include "UI/CatchLobbyLayout.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "State/CIPlayerState.h"

TSharedRef<SWidget> UCatchLobbyPlayerRowWidget::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetHeightOverride(86);
        WidgetTree->RootWidget = Size;
        Background = WidgetTree->ConstructWidget<UBorder>();
        Background->SetPadding(FMargin(20, 12));
        Size->AddChild(Background);
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        Background->AddChild(Row);
        NameText = CatchLobbyLayout::MakeText(WidgetTree, TEXT("PlayerName"), TEXT(""), 21, CatchLobbyLayout::White);
        auto* NameSlot = Row->AddChildToHorizontalBox(NameText);
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        NameSlot->SetVerticalAlignment(VAlign_Center);
        NameText->SetClipping(EWidgetClipping::ClipToBounds);
        NameText->SetVisibility(ESlateVisibility::Visible);
        SelfText = CatchLobbyLayout::MakeText(WidgetTree, TEXT("SelfBadge"), TEXT("나"), 18, CatchLobbyLayout::Cyan);
        auto* SelfSlot = Row->AddChildToHorizontalBox(SelfText);
        SelfSlot->SetPadding(FMargin(12,0,20,0));
        SelfSlot->SetVerticalAlignment(VAlign_Center);
        RoleText = CatchLobbyLayout::MakeText(WidgetTree, TEXT("Role"), TEXT("미선택"), 20, CatchLobbyLayout::Muted);
        Row->AddChildToHorizontalBox(RoleText)->SetVerticalAlignment(VAlign_Center);
        SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    }
    return Super::RebuildWidget();
}
void UCatchLobbyPlayerRowWidget::SetPlayerInfo(APlayerState* State, bool bSelf)
{
    if (!State) return;
    TakeWidget();
    FString Name = State->GetPlayerName();
    if (Name.IsEmpty()) Name = FString::Printf(TEXT("Player %d"), State->GetPlayerId());
    const FString DisplayName = Name.Len() > 18 ? Name.Left(12) + TEXT("…") + Name.Right(4) : Name;
    NameText->SetText(FText::FromString(DisplayName));
    NameText->SetToolTipText(FText::FromString(Name));
    SelfText->SetVisibility(bSelf ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    CatchLobbyLayout::StylePanel(Background,
        bSelf ? FLinearColor(.018f,.095f,.12f,1) : FLinearColor(.026f,.037f,.052f,1),
        bSelf ? CatchLobbyLayout::Cyan : FLinearColor(.12f,.16f,.20f,1), 10.f);
    const ACIPlayerState* PS = Cast<ACIPlayerState>(State);
    const ECIPlayerRole Role = PS ? PS->PreferredRole : ECIPlayerRole::None;
    RoleText->SetText(FText::FromString(Role == ECIPlayerRole::Police ? TEXT("경찰") :
        Role == ECIPlayerRole::Thief ? TEXT("도둑") : TEXT("미선택")));
    RoleText->SetColorAndOpacity(FSlateColor(Role == ECIPlayerRole::Police ? CatchLobbyLayout::Cyan :
        Role == ECIPlayerRole::Thief ? CatchLobbyLayout::Gold : CatchLobbyLayout::Muted));
}
