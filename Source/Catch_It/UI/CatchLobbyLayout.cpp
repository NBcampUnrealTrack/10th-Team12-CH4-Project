#include "UI/CatchLobbyLayout.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Components/TextBlock.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"

UTextBlock* CatchLobbyLayout::MakeText(UWidgetTree* T, FName Name, const TCHAR* Text, int32 Size, FLinearColor Color)
{
    auto* V=T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);
    V->SetText(FText::FromString(Text));
    FSlateFontInfo Font=V->GetFont(); Font.Size=Size; V->SetFont(Font);
    V->SetColorAndOpacity(FSlateColor(Color));
    V->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
    V->SetVisibility(ESlateVisibility::HitTestInvisible);
    return V;
}
void CatchLobbyLayout::StylePanel(UBorder* Panel,FLinearColor Fill,FLinearColor Outline,float Radius)
{
    Panel->SetBrush(FSlateRoundedBoxBrush(Fill,Radius,Outline,1.5f));
    Panel->SetBrushColor(FLinearColor::White);
}
void CatchLobbyLayout::Build(UWidgetTree* T)
{
    auto Put=[](UCanvasPanel* Parent,UWidget* W,float X,float Y,float Width,float Height)
    {
        auto* S=Parent->AddChildToCanvas(W); S->SetPosition(FVector2D(X,Y)); S->SetSize(FVector2D(Width,Height));
    };
    auto* Outer=T->ConstructWidget<UBorder>(UBorder::StaticClass(),TEXT("ScreenBackground"));
    Outer->SetBrushColor(FLinearColor(.004f,.007f,.012f,1)); Outer->SetPadding(FMargin(0)); T->RootWidget=Outer;
    auto* Scale=T->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(),TEXT("ResponsiveScale"));
    Scale->SetStretch(EStretch::ScaleToFit); Outer->AddChild(Scale);
    auto* Size=T->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("Design1600x900"));
    Size->SetWidthOverride(1600);Size->SetHeightOverride(900);Scale->AddChild(Size);
    auto* Canvas=T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("LobbyCanvas"));Size->AddChild(Canvas);
    auto Text=[&](UCanvasPanel* P,const TCHAR* N,const TCHAR* S,float X,float Y,float W,float H,int32 F,FLinearColor C)
    {
        auto* V=MakeText(T,FName(N),S,F,C);Put(P,V,X,Y,W,H);return V;
    };
    auto Panel=[&](UCanvasPanel* P,const TCHAR* N,float X,float Y,float W,float H,FLinearColor Fill,FLinearColor Line)
    {
        auto* B=T->ConstructWidget<UBorder>(UBorder::StaticClass(),FName(N));
        StylePanel(B,Fill,Line,18);B->SetPadding(FMargin(0));Put(P,B,X,Y,W,H);return B;
    };
    if(auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Chanho/UI/Art/T_MainMenuMuseum.T_MainMenuMuseum")))
    {
        auto* BG=T->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("MuseumBackground"));BG->SetBrushFromTexture(Texture);
        BG->SetColorAndOpacity(FLinearColor(.28f,.33f,.40f,1));BG->SetVisibility(ESlateVisibility::HitTestInvisible);Put(Canvas,BG,0,0,1600,900);
    }
    Panel(Canvas,TEXT("TitleAccent"),48,45,5,57,Cyan,Cyan);
    Text(Canvas,TEXT("LobbyTitle"),TEXT("대기방"),72,32,640,82,52,White);
    Text(Canvas,TEXT("LobbySubtitle"),TEXT("역할을 선택하고 동료를 기다리세요"),74,114,1000,38,20,Muted);
    Panel(Canvas,TEXT("RosterPanel"),48,184,554,620,FLinearColor(.012f,.022f,.035f,.96f),FLinearColor(.15f,.20f,.25f,1));
    Text(Canvas,TEXT("RosterTitle"),TEXT("접속한 플레이어"),76,210,340,52,29,White);
    auto* Count=Text(Canvas,TEXT("PlayerCount"),TEXT("접속 대기"),400,219,170,38,20,Muted);Count->SetJustification(ETextJustify::Right);
    Panel(Canvas,TEXT("RosterDivider"),76,278,498,1,FLinearColor(.12f,.17f,.22f,1),FLinearColor(.12f,.17f,.22f,1));
    auto* Scroll=T->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(),TEXT("PlayerScroll"));Put(Canvas,Scroll,76,302,498,422);
    auto* List=T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("PlayerList"));Scroll->AddChild(List);
    Text(Canvas,TEXT("RosterHint"),TEXT("내 플레이어는 항상 맨 위에 표시됩니다"),76,750,495,30,16,Muted);
    Panel(Canvas,TEXT("RolePanel"),626,184,926,620,FLinearColor(.012f,.022f,.035f,.96f),FLinearColor(.15f,.20f,.25f,1));
    Text(Canvas,TEXT("RoleTitle"),TEXT("역할 선택"),658,210,800,52,29,White);
    auto* Art=LoadObject<UTexture2D>(nullptr,TEXT("/Game/YunHongIn/UI/Art/T_LobbyRoles.T_LobbyRoles"));
    for(int32 I=0;I<2;++I)
    {
        const bool Police=I==0; const float X=658+I*438; const FLinearColor Accent=Police?Cyan:Gold;
        auto* Card=Panel(Canvas,Police?TEXT("PoliceCard"):TEXT("ThiefCard"),X,286,410,476,
            Police?FLinearColor(.015f,.04f,.07f,.98f):FLinearColor(.055f,.035f,.018f,.98f),Accent);
        if(Art)
        {
            auto* Image=T->ConstructWidget<UImage>(UImage::StaticClass(),Police?TEXT("PoliceArtwork"):TEXT("ThiefArtwork"));
            FSlateBrush Brush;Brush.SetResourceObject(Art);Brush.ImageSize=FVector2D(360,290);
            Brush.SetUVRegion(FBox2f(FVector2f(I*.5f,0),FVector2f((I+1)*.5f,1)));
            Image->SetBrush(Brush);Image->SetVisibility(ESlateVisibility::HitTestInvisible);Put(Canvas,Image,X+25,304,360,290);
        }
        auto* Title=Text(Canvas,Police?TEXT("PoliceTitle"):TEXT("ThiefTitle"),Police?TEXT("경찰"):TEXT("도둑"),X+25,594,360,62,42,White);
        Title->SetJustification(ETextJustify::Center);
        auto* B=T->ConstructWidget<UButton>(UButton::StaticClass(),Police?TEXT("PoliceButton"):TEXT("ThiefButton"));
        FButtonStyle Style=B->GetStyle();
        Style.Normal=FSlateRoundedBoxBrush(Police?FLinearColor(.015f,.15f,.22f,1):FLinearColor(.19f,.10f,.025f,1),10.f,Accent,1.5f);
        Style.Hovered=FSlateRoundedBoxBrush(Police?FLinearColor(.02f,.29f,.37f,1):FLinearColor(.32f,.19f,.05f,1),10.f,Accent,2.f);
        Style.Pressed=FSlateRoundedBoxBrush(Police?FLinearColor(.01f,.10f,.16f,1):FLinearColor(.12f,.07f,.015f,1),10.f,Accent,2.f);
        Style.NormalPadding=FMargin(10);Style.PressedPadding=FMargin(10);B->SetStyle(Style);
        B->AddChild(MakeText(T,Police?TEXT("PoliceButtonLabel"):TEXT("ThiefButtonLabel"),Police?TEXT("경찰 선택"):TEXT("도둑 선택"),23,White));
        Put(Canvas,B,X+25,674,360,62);
    }
    Text(Canvas,TEXT("ConnectionStatus"),TEXT("플레이어 정보를 불러오는 중..."),52,838,1050,34,18,FLinearColor(.15f,.82f,.45f,1));
}
