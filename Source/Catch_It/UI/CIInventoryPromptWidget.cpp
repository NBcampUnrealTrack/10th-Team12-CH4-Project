#include "UI/CIInventoryPromptWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"

TSharedRef<SWidget> UCIInventoryPromptWidget::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        // 중앙 상호작용 글씨와 떨어진 아래쪽에 짧게 표시함
        UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
        WidgetTree->RootWidget = Root;
        USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
        Size->SetWidthOverride(440.f);
        UCanvasPanelSlot* Position = Root->AddChildToCanvas(Size);
        Position->SetAnchors(FAnchors(.5f, .76f));
        Position->SetAlignment(FVector2D(.5f, .5f));
        Position->SetAutoSize(true);
        UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
        Card->SetBrushColor(FLinearColor(.025f, .035f, .05f, .94f));
        Card->SetPadding(FMargin(22.f, 18.f));
        Size->SetContent(Card);
        UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        Card->SetContent(Row);
        USizeBox* IconSize = WidgetTree->ConstructWidget<USizeBox>();
        IconSize->SetWidthOverride(26.f);
        IconSize->SetHeightOverride(26.f);
        NoticeIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_NoticeIcon"));
        IconSize->SetContent(NoticeIcon);
        UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(IconSize);
        IconSlot->SetVerticalAlignment(VAlign_Center);
        IconSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
        MessageText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_InventoryMessage"));
        FSlateFontInfo Font = MessageText->GetFont();
        Font.Size = 18;
        MessageText->SetFont(Font);
        MessageText->SetAutoWrapText(true);
        MessageText->SetJustification(ETextJustify::Center);
        UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(MessageText);
        TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        TextSlot->SetVerticalAlignment(VAlign_Center);
    }
    return Super::RebuildWidget();
}

void UCIInventoryPromptWidget::ShowNotice(const FText& Message, UTexture2D* KeyIcon)
{
    if (!MessageText || !NoticeIcon) return;
    const FLinearColor Accent = KeyIcon ? FLinearColor(1.f, .78f, .3f) : FLinearColor(.86f, .89f, .93f);
    NoticeIcon->SetBrushFromTexture(KeyIcon);
    NoticeIcon->SetColorAndOpacity(Accent);
    // 아이콘이 없는 알림은 아이콘 자리까지 접어서 빈 여백을 남기지 않음
    NoticeIcon->GetParent()->SetVisibility(KeyIcon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    MessageText->SetColorAndOpacity(FSlateColor(Accent));
    MessageText->SetText(Message);
    SetVisibility(ESlateVisibility::HitTestInvisible);
}
