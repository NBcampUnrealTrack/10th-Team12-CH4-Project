#include "UI/CatchLobbyPlayerRowWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "State/CIPlayerState.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace CatchLobbyRowPrivate
{
    const FLinearColor White(.89f, .93f, .98f, 1);
    const FLinearColor Muted(.43f, .53f, .64f, 1);
    const FLinearColor Cyan(.02f, .78f, .94f, 1);
    const FLinearColor Gold(.95f, .58f, .16f, 1);

    UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const TCHAR* Text,
        int32 Size, FLinearColor Color)
    {
        auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Label->SetText(FText::FromString(Text));
        FSlateFontInfo Font = Label->GetFont();
        Font.Size = Size;
        Label->SetFont(Font);
        Label->SetColorAndOpacity(FSlateColor(Color));
        Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        Label->SetVisibility(ESlateVisibility::HitTestInvisible);
        return Label;
    }
}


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
        NameText = CatchLobbyRowPrivate::MakeText(WidgetTree, TEXT("PlayerName"), TEXT(""), 21, CatchLobbyRowPrivate::White);
        auto* NameSlot = Row->AddChildToHorizontalBox(NameText);
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        NameSlot->SetVerticalAlignment(VAlign_Center);
        NameText->SetClipping(EWidgetClipping::ClipToBounds);
        NameText->SetVisibility(ESlateVisibility::Visible);
        SelfText = CatchLobbyRowPrivate::MakeText(WidgetTree, TEXT("SelfBadge"), TEXT("나"), 18, CatchLobbyRowPrivate::Cyan);
        auto* SelfSlot = Row->AddChildToHorizontalBox(SelfText);
        SelfSlot->SetPadding(FMargin(12,0,20,0));
        SelfSlot->SetVerticalAlignment(VAlign_Center);
        RoleText = CatchLobbyRowPrivate::MakeText(WidgetTree, TEXT("Role"), TEXT("미선택"), 20, CatchLobbyRowPrivate::Muted);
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
    const FLinearColor Fill = bSelf ? FLinearColor(.018f,.095f,.12f,1) : FLinearColor(.026f,.037f,.052f,1);
    const FLinearColor Outline = bSelf ? CatchLobbyRowPrivate::Cyan : FLinearColor(.12f,.16f,.20f,1);
    Background->SetBrush(FSlateRoundedBoxBrush(Fill, 10.f, Outline, 1.5f));
    Background->SetBrushColor(FLinearColor::White);
    const ACIPlayerState* PS = Cast<ACIPlayerState>(State);
    const ECIPlayerRole Role = PS ? PS->PreferredRole : ECIPlayerRole::None;
    RoleText->SetText(FText::FromString(Role == ECIPlayerRole::Police ? TEXT("경찰") :
        Role == ECIPlayerRole::Thief ? TEXT("도둑") : TEXT("미선택")));
    RoleText->SetColorAndOpacity(FSlateColor(Role == ECIPlayerRole::Police ? CatchLobbyRowPrivate::Cyan :
        Role == ECIPlayerRole::Thief ? CatchLobbyRowPrivate::Gold : CatchLobbyRowPrivate::Muted));
}
