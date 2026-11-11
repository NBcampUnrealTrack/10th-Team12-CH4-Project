#include "UI/CIInventoryPromptWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

TSharedRef<SWidget> UCIInventoryPromptWidget::RebuildWidget()
{
    if (!WidgetTree->RootWidget)
    {
        // 중복 아이템 안내만 잠깐 보여줌. 이동이나 키 입력은 가로채지 않음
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
        MessageText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_InventoryMessage"));
        FSlateFontInfo Font = MessageText->GetFont();
        Font.Size = 18;
        MessageText->SetFont(Font);
        MessageText->SetAutoWrapText(true);
        MessageText->SetJustification(ETextJustify::Center);
        Card->SetContent(MessageText);
    }
    return Super::RebuildWidget();
}

void UCIInventoryPromptWidget::ShowNotice(const FText& Message)
{
    MessageText->SetText(Message);
    SetVisibility(ESlateVisibility::HitTestInvisible);
}
