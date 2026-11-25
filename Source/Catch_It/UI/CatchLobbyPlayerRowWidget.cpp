// CatchLobbyPlayerRowWidget.cpp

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
    // 이름은 밝은 색, 미선택 역할은 회색, 본인과 경찰은 청록색, 도둑은 금색으로 표시.
    const FLinearColor White(.89f, .93f, .98f, 1);
    const FLinearColor Muted(.43f, .53f, .64f, 1);
    const FLinearColor Cyan(.02f, .78f, .94f, 1);
    const FLinearColor Gold(.95f, .58f, .16f, 1);

    // 지정한 이름과 내용으로 텍스트 블록을 만들고, 공통 글자 스타일을 적용.
    UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const TCHAR* Text,
        int32 Size, FLinearColor Color)
    {
        // 전달받은 WidgetTree에 텍스트 블록을 생성.
        auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		// 텍스트 블록에 전달받은 문자열을 설정.
        Label->SetText(FText::FromString(Text));

        // 기존 폰트 설정에서 글자 크기를 변경하고, 전달받은 글자 색상을 적용.
        FSlateFontInfo Font = Label->GetFont();
        Font.Size = Size;
        Label->SetFont(Font);
        Label->SetColorAndOpacity(FSlateColor(Color));
        // 텍스트가 표시 영역을 넘으면 말줄임표로 표시.
        Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        // 텍스트는 보이되 마우스 입력 대상에서는 제외.
        Label->SetVisibility(ESlateVisibility::HitTestInvisible);

        return Label;
    }
}

TSharedRef<SWidget> UCatchLobbyPlayerRowWidget::RebuildWidget()
{
    // 위젯 구조가 아직 없을 때만 생성.
    if (!WidgetTree->RootWidget)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>();
        // 행의 높이를 72으로 지정.
        // (최대 인원이 4명인 경우, 86으로 지정)
        Size->SetHeightOverride(72);
        // SizeBox를 최상위 위젯으로 지정.
        WidgetTree->RootWidget = Size;

        // 배경 Border를 생성.
        Background = WidgetTree->ConstructWidget<UBorder>();
        // 배경 안쪽에 좌우 20, 상하 12의 여백을 설정.
        Background->SetPadding(FMargin(20, 12));
		// Background를 SizeBox의 하위 위젯으로 이동.
        Size->AddChild(Background);

        // 이름, 본인 표시, 역할을 가로로 배치할 HorizontalBox를 배경 안에 추가.
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		// HorizontalBox를 배경 Border의 하위 위젯으로 이동.
        Background->AddChild(Row);

        // 플레이어 이름 텍스트를 생성. 실제 이름은 SetPlayerInfo에서 설정.
        NameText = CatchLobbyRowPrivate::MakeText(WidgetTree, TEXT("PlayerName"), TEXT(""), 21, CatchLobbyRowPrivate::White);
		// HorizontalBox의 하위 위젯으로 NameText를 추가.
        auto* NameSlot = Row->AddChildToHorizontalBox(NameText);
        // 본인 표시와 역할 영역을 제외한 남은 가로 공간을 이름 영역에 할당.
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        // 이름을 세로 중앙에 배치.
        NameSlot->SetVerticalAlignment(VAlign_Center);
		// 이름 텍스트가 표시 영역을 넘으면 말줄임표로 표시.
        NameText->SetClipping(EWidgetClipping::ClipToBounds);
        // 이름은 마우스 입력 대상에 포함하여, 마우스를 올리면 전체 이름 툴팁을 볼 수 있도록 설정.
        NameText->SetVisibility(ESlateVisibility::Visible);

        // 본인에게만 표시할 "나" 텍스트를 생성.
        SelfText = CatchLobbyRowPrivate::MakeText(WidgetTree, TEXT("SelfBadge"), TEXT("나"), 18, CatchLobbyRowPrivate::Cyan);
		// HorizontalBox의 하위 위젯으로 SelfText를 추가.
        auto* SelfSlot = Row->AddChildToHorizontalBox(SelfText);
        // "나" 표시의 왼쪽에 12, 오른쪽에 20의 여백 추가.
        SelfSlot->SetPadding(FMargin(12,0,20,0));
		// "나" 표시를 세로 중앙에 배치.
        SelfSlot->SetVerticalAlignment(VAlign_Center);

        // 역할 텍스트를 미선택 상태로 생성하고, 가로 행의 마지막에 배치.
        RoleText = CatchLobbyRowPrivate::MakeText(WidgetTree, TEXT("Role"), TEXT("미선택"), 20, CatchLobbyRowPrivate::Muted);
        Row->AddChildToHorizontalBox(RoleText)->SetVerticalAlignment(VAlign_Center);

        // 행 자체는 마우스 입력을 받지 않되, 이름 텍스트 같은 자식 위젯은 입력을 받을 수 있도록 설정.
        SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    }

    // 구성한 UMG 위젯 구조를 바탕으로 부모 클래스가 실제 화면에 사용할 Slate 위젯을 반환.
    return Super::RebuildWidget();
}

void UCatchLobbyPlayerRowWidget::SetPlayerInfo(APlayerState* State, bool bSelf)
{
    // PlayerState가 전달되지 않았으면 갱신하지 않는다.
    if (!State)
    {
        return;
    }

    // 화면 위젯이 아직 생성되지 않았다면 RebuildWidget함수를 호출.
    // 학습 필요.
    TakeWidget();

    FString Name = State->GetPlayerName();
    // 플레이어 이름이 비어 있으면 Player와 플레이어 ID를 조합한 이름을 사용.
    if (Name.IsEmpty())
    {
        Name = FString::Printf(TEXT("Player %d"), State->GetPlayerId());
    }

    // 이름이 18자를 넘으면 앞 12자와 뒤 4자 사이에 말줄임표를 넣어 표시.
    const FString DisplayName = Name.Len() > 18 ? Name.Left(12) + TEXT("…") + Name.Right(4) : Name;
    // 줄인 이름을 화면에 표시할 NameText에 할당.
    NameText->SetText(FText::FromString(DisplayName));
    // 이름 위에 마우스를 올렸을 때는 생략하지 않은 전체 이름을 표시.
    NameText->SetToolTipText(FText::FromString(Name));

    // 본인이면 "나" 표시를 보여주고, 다른 플레이어이면 숨기면서 해당 공간도 제거.
    SelfText->SetText(NSLOCTEXT("CILobby", "You", "나"));
    SelfText->SetVisibility(bSelf ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

    // 접속한 플레이어의 Ready 상태를 bool 자료형으로 저장.
    const ACIPlayerState* PlayerState = Cast<ACIPlayerState>(State);
    const bool bReady = PlayerState && PlayerState->bLobbyReady;

    // Ready한 행만 청록색으로 강조하고, 준비를 해제하면 기본 색으로 되돌린다.
    const FLinearColor Fill = bReady ? FLinearColor(.018f,.095f,.12f,1) : FLinearColor(.026f,.037f,.052f,1);
    const FLinearColor Outline = bReady ? CatchLobbyRowPrivate::Cyan : FLinearColor(.12f,.16f,.20f,1);

    // 모서리 반경 10, 테두리 두께 1.5의 둥근 배경 브러시를 적용.
    Background->SetBrush(FSlateRoundedBoxBrush(Fill, 10.f, Outline, 1.5f));
    // 브러시에 곱해지는 색상을 흰색으로 설정하여 지정한 배경과 테두리 색상을 유지.
    Background->SetBrushColor(FLinearColor::White);

    // PlayerState에서 선택한 역할을 가져와 PlayerRole에 저장.
    const ECIPlayerRole PlayerRole = PlayerState ? PlayerState->PreferredRole : ECIPlayerRole::None;

    // 선택한 역할에 따라 경찰, 도둑, 미선택 중 하나를 표시.
    RoleText->SetText(PlayerRole == ECIPlayerRole::Police ? NSLOCTEXT("CILobby", "Police", "경찰") :
        PlayerRole == ECIPlayerRole::Thief ? NSLOCTEXT("CILobby", "Thief", "도둑") :
        NSLOCTEXT("CILobby", "Unselected", "미선택"));

    // 역할 글자 색상을 경찰은 청록색, 도둑은 금색, 미선택은 회색으로 설정.
    RoleText->SetColorAndOpacity(FSlateColor(
            PlayerRole == ECIPlayerRole::Police ? CatchLobbyRowPrivate::Cyan :
            PlayerRole == ECIPlayerRole::Thief ? CatchLobbyRowPrivate::Gold :
            CatchLobbyRowPrivate::Muted
        )
    );
}