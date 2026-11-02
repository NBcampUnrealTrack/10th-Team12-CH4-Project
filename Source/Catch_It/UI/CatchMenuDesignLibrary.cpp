#include "UI/CatchMenuDesignLibrary.h"
#if WITH_EDITOR
#include "UI/CatchMainMenuWidget.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Texture2D.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#endif

bool UCatchMenuDesignLibrary::BuildMainMenuDesign()
{
#if WITH_EDITOR
	UWidgetBlueprint* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/Chanho/UI/WBP_MainMenu.WBP_MainMenu"));
	if(!BP||!BP->WidgetTree||BP->WidgetTree->RootWidget) { UE_LOG(LogTemp,Error,TEXT("Menu authoring requires the backed-up empty WBP_MainMenu."));return false; }
	BP->Modify(); BP->ParentClass=UCatchMainMenuWidget::StaticClass();
	UWidgetTree* T=BP->WidgetTree;T->Modify();
	const FLinearColor Cream(.95f,.88f,.70f,1),White(.88f,.91f,.94f,1),Muted(.48f,.57f,.64f,1),Cyan(.22f,.86f,1.f,1),Navy(.012f,.025f,.045f,.96f);
	auto Put=[](UCanvasPanel* Parent,UWidget* W,float X,float Y,float Width,float Height)
	{
		UCanvasPanelSlot* Slot=Parent->AddChildToCanvas(W);Slot->SetPosition(FVector2D(X,Y));Slot->SetSize(FVector2D(Width,Height));return Slot;
	};
	auto Text=[&](UCanvasPanel* Parent,const TCHAR* Name,const TCHAR* Content,float X,float Y,float W,float H,int32 Size,FLinearColor Color)
	{
		UTextBlock* V=T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),FName(Name));V->SetText(FText::FromString(Content));
		FSlateFontInfo Font=V->GetFont();Font.Size=Size;V->SetFont(Font);V->SetColorAndOpacity(FSlateColor(Color));V->SetAutoWrapText(true);
		V->SetVisibility(ESlateVisibility::HitTestInvisible);Put(Parent,V,X,Y,W,H);return V;
	};
	auto Button=[&](UCanvasPanel* Parent,const TCHAR* Name,const TCHAR* Label,float X,float Y,float W,float H,bool Primary=false)
	{
		UButton* B=T->ConstructWidget<UButton>(UButton::StaticClass(),FName(Name));
		FButtonStyle Style=B->GetStyle();
		Style.Normal.DrawAs=ESlateBrushDrawType::Box;Style.Normal.TintColor=FSlateColor(Primary?FLinearColor(.035f,.16f,.20f,.90f):FLinearColor(.025f,.045f,.065f,.50f));
		Style.Hovered.DrawAs=ESlateBrushDrawType::Box;Style.Hovered.TintColor=FSlateColor(FLinearColor(.06f,.26f,.32f,.96f));
		Style.Pressed.DrawAs=ESlateBrushDrawType::Box;Style.Pressed.TintColor=FSlateColor(FLinearColor(.10f,.36f,.41f,1));
		Style.NormalPadding=FMargin(22,8);Style.PressedPadding=FMargin(24,10,20,6);B->SetStyle(Style);
		UTextBlock* LabelWidget=T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),FName(*(FString(Name)+TEXT("_Label"))));
		LabelWidget->SetText(FText::FromString(Label));FSlateFontInfo Font=LabelWidget->GetFont();Font.Size=26;LabelWidget->SetFont(Font);LabelWidget->SetColorAndOpacity(FSlateColor(Primary?Cyan:White));B->AddChild(LabelWidget);
		Put(Parent,B,X,Y,W,H);return B;
	};
	auto* Root=T->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(),TEXT("CatchMainRoot"));Root->SetStretch(EStretch::ScaleToFit);T->RootWidget=Root;
	auto* Size=T->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("Design1920x1080"));Size->SetWidthOverride(1920);Size->SetHeightOverride(1080);Root->AddChild(Size);
	auto* Canvas=T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("MenuCanvas"));Size->AddChild(Canvas);
	auto* BG=T->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("MuseumBackground"));
	UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Chanho/UI/Art/T_MainMenuMuseum.T_MainMenuMuseum"));if(!Texture)return false;
	BG->SetBrushFromTexture(Texture);BG->SetVisibility(ESlateVisibility::HitTestInvisible);Put(Canvas,BG,0,0,1920,1080);
	Text(Canvas,TEXT("Text_Title"),TEXT("Catch It!"),145,130,600,158,112,Cream);
	Text(Canvas,TEXT("Text_Subtitle"),TEXT("경 찰 과   도 둑"),160,300,530,54,25,Cream);
	Text(Canvas,TEXT("Text_Genre"),TEXT("1:1 추격 · 잠입 · 탈출"),160,360,500,44,19,Muted);
	Button(Canvas,TEXT("Btn_Play"),TEXT("게임 시작"),145,445,480,70,true);
	Button(Canvas,TEXT("Btn_Rules"),TEXT("How To Play  ·  게임 규칙"),145,535,480,70);
	Button(Canvas,TEXT("Btn_Options"),TEXT("옵션"),145,625,480,70);
	Button(Canvas,TEXT("Btn_Credits"),TEXT("크레딧"),145,715,480,70);
	Button(Canvas,TEXT("Btn_Quit"),TEXT("게임 종료"),145,805,480,70);
	Text(Canvas,TEXT("Text_Footer"),TEXT("Catch It!  /  Team 12"),160,984,500,36,16,Muted);
	auto* Switch=T->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(),TEXT("PageSwitcher"));Put(Canvas,Switch,740,130,1040,820);
	Switch->AddChild(T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("Page_Empty")));
	auto Page=[&](int32 Index,const TCHAR* Title,const TCHAR* Subtitle)
	{
		auto* Border=T->ConstructWidget<UBorder>(UBorder::StaticClass(),FName(*FString::Printf(TEXT("Page%d_Background"),Index)));Border->SetBrushColor(Navy);Border->SetPadding(FMargin(0));
		auto* P=T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),FName(*FString::Printf(TEXT("Page%d_Content"),Index)));Border->AddChild(P);Switch->AddChild(Border);
		Text(P,*FString::Printf(TEXT("Page%d_Title"),Index),Title,62,54,900,70,40,Cream);
		Text(P,*FString::Printf(TEXT("Page%d_Subtitle"),Index),Subtitle,64,132,900,65,20,Muted);
		Button(P,*FString::Printf(TEXT("Btn_Back%d"),Index),TEXT("돌아가기"),62,704,240,60);return P;
	};
	auto* Play=Page(1,TEXT("게임 시작"),TEXT("함께 플레이할 상대를 만나세요."));
	Button(Play,TEXT("Btn_Host"),TEXT("방 만들기"),64,240,900,110,true);
	Text(Play,TEXT("Text_HostHint"),TEXT("새로운 방을 만들고 상대를 기다립니다."),82,365,850,55,22,White);
	Button(Play,TEXT("Btn_Find"),TEXT("방 찾기"),64,468,900,110);
	Text(Play,TEXT("Text_FindHint"),TEXT("입장할 수 있는 방을 찾아 함께 시작합니다."),82,596,850,55,22,White);
	auto* Rules=Page(2,TEXT("How To Play"),TEXT("정전된 보석 박물관에서 펼쳐지는 1:1 추격전"));
	Text(Rules,TEXT("Rules_CopTitle"),TEXT("경찰  /  찾아내고 체포하세요"),64,220,900,54,27,Cyan);
	Text(Rules,TEXT("Rules_Cop"),TEXT("손전등으로 도둑의 흔적을 추적하세요.\n은신처를 확인하고, 제한 시간 안에 도둑을 체포하면 승리합니다."),64,283,900,100,23,White);
	Text(Rules,TEXT("Rules_ThiefTitle"),TEXT("도둑  /  열쇠를 찾고 탈출하세요"),64,418,900,54,27,Cream);
	Text(Rules,TEXT("Rules_Thief"),TEXT("가구를 수색해 열쇠와 도주 아이템을 모으세요.\n경찰의 시야를 피해 탈출문을 열고 빠져나가면 승리합니다."),64,481,900,100,23,White);
	Text(Rules,TEXT("Rules_Time"),TEXT("준비 30초  ·  마지막 5초 정전  ·  본게임 3분\n시간이 끝나면 경찰 승리"),64,618,900,65,20,Muted);
	auto* Options=Page(3,TEXT("옵션"),TEXT("사운드"));
	Text(Options,TEXT("Text_MasterLabel"),TEXT("전체 음량"),64,245,650,60,29,White);
	Text(Options,TEXT("Text_Volume"),TEXT("80%"),812,245,150,60,29,Cyan);
	auto* Slider=T->ConstructWidget<USlider>(USlider::StaticClass(),TEXT("Slider_Master"));Slider->SetValue(.8f);Slider->SetStepSize(.05f);Slider->SetSliderBarColor(Muted);Slider->SetSliderHandleColor(Cyan);Put(Options,Slider,64,340,900,54);
	auto* Mute=T->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(),TEXT("Check_Mute"));Put(Options,Mute,64,450,60,60);
	Text(Options,TEXT("Text_MuteLabel"),TEXT("음소거"),145,458,600,55,27,White);
	Button(Options,TEXT("Btn_PreviewSound"),TEXT("테스트 소리"),64,565,350,64);
	Text(Options,TEXT("Text_AudioSaved"),TEXT("변경한 설정은 자동으로 저장됩니다."),450,580,520,55,20,Muted);
	auto* Credits=Page(4,TEXT("크레딧"),TEXT("Catch It!  /  Team 12"));
	Text(Credits,TEXT("Credits_Team"),TEXT("네트워크    윤홍인\n캐릭터       박성빈\n상호작용    손해주\n게임 규칙   방경욱\nUI / LEVEL  신찬호"),64,220,900,270,25,White);
	Text(Credits,TEXT("Credits_Assets"),TEXT("개발 도구  Unreal Engine 5.6\n메뉴 배경  OpenAI 이미지 생성 도구로 제작\n테스트 효과음  프로젝트 제작 음원\n추가 사용 에셋과 라이선스는 도입 시 갱신합니다."),64,514,900,160,20,Muted);
	auto* Quit=Page(5,TEXT("게임 종료"),TEXT("Catch It!을 종료할까요?"));
	Text(Quit,TEXT("Quit_Message"),TEXT("다음 추격전에서 다시 만나요."),64,280,900,100,27,White);
	Button(Quit,TEXT("Btn_QuitConfirmed"),TEXT("종료하기"),64,470,900,90,true);
	auto* Host=Page(6,TEXT("방 만들기"),TEXT("방 이름을 정하고 상대를 초대하세요."));
	Text(Host,TEXT("Text_RoomLabel"),TEXT("방 이름"),64,230,900,50,25,White);
	auto* Input=T->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(),TEXT("Input_RoomName"));Input->SetHintText(FText::FromString(TEXT("1~24자로 입력")));Input->WidgetStyle.TextStyle.Font.Size=26;Put(Host,Input,64,305,900,76);
	Button(Host,TEXT("Btn_Create"),TEXT("방 만들기"),64,455,900,88,true);
	Text(Host,TEXT("Status_Host"),TEXT(""),64,575,900,100,21,Cyan);
	auto* Find=Page(7,TEXT("방 찾기"),TEXT("입장할 수 있는 방을 확인하세요."));
	Text(Find,TEXT("Status_Find"),TEXT("온라인 방 목록은 네트워크 시스템 연결 후 표시됩니다."),64,280,900,180,25,White);
	Button(Find,TEXT("Btn_RefreshRooms"),TEXT("새로고침"),64,520,900,80,true);
	Switch->SetActiveWidgetIndex(0);Switch->SetVisibility(ESlateVisibility::Collapsed);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	FCompilerResultsLog Results;FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::None,&Results);
	BP->MarkPackageDirty();
	UE_LOG(LogTemp,Display,TEXT("CATCH MENU DESIGN COMPLETE: %d errors, %d warnings"),Results.NumErrors,Results.NumWarnings);
	return Results.NumErrors==0;
#else
	return false;
#endif
}
