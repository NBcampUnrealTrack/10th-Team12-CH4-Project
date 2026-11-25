// CatchLobbyWidget.cpp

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
#include "Engine/GameInstance.h"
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

void UCatchLobbyWidget::NativeConstruct()
{
    Super::NativeConstruct();

	// 대기방 UI가 포커스를 받을 수 있도록 설정.
    SetIsFocusable(true);
	// 대기방 UI의 상태 텍스트 블록을 찾아서 StatusText 변수에 할당.
    StatusText = Cast<UTextBlock>(GetWidgetFromName(TEXT("ConnectionStatus")));

    if (PoliceButton)
    {
		// 경찰 역할 선택 버튼의 클릭 이벤트에 SelectPolice 함수를 바인딩.
        PoliceButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectPolice);
    }
    if (ThiefButton)
    {
		// 도둑 역할 선택 버튼의 클릭 이벤트에 SelectThief 함수를 바인딩.
        ThiefButton->OnClicked.AddUniqueDynamic(this, &ThisClass::SelectThief);
    }
    if (ReadyButton)
    {
        // Ready 버튼의 클릭 이벤트에 OnClickReady 함수를 바인딩.
        ReadyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::OnClickReady);
    }
    if (LeaveLobbyButton)
    {
        // LeaveLobby 버튼의 클릭 이벤트에 OnClickLeaveLobby 함수를 바인딩.
        LeaveLobbyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::OnClickLeaveLobby);
    }

    if (UTextBlock* LeaveLabel = Cast<UTextBlock>(GetWidgetFromName(TEXT("LeaveLobbyButtonLabel"))))
        LeaveLabel->SetText(NSLOCTEXT("CILobby", "LeaveLobby", "로비 나가기"));
    LastRoster.Empty();

	// 대기방 UI를 새로고침하여 초기 상태를 설정.
    RefreshLobby();
	// 0.2초마다 RefreshLobby 함수를 호출하여 대기방 UI를 새로고침.
    GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ThisClass::RefreshLobby, .2f, true);
}

void UCatchLobbyWidget::NativeDestruct()
{
    if (UWorld* World = GetWorld())
    {
		// 대기방 UI가 제거될 때, RefreshTimer를 정리하여 메모리 누수를 방지.
        World->GetTimerManager().ClearTimer(RefreshTimer);
    }

    if (PoliceButton)
    {
		// 경찰 역할 선택 버튼의 클릭 이벤트를 제거하여 메모리 누수를 방지.
        PoliceButton->OnClicked.RemoveDynamic(this, &ThisClass::SelectPolice);
    }
    if (ThiefButton)
    {
		// 도둑 역할 선택 버튼의 클릭 이벤트를 제거하여 메모리 누수를 방지.
        ThiefButton->OnClicked.RemoveDynamic(this, &ThisClass::SelectThief);
    }
    if (ReadyButton)
    {
        // Ready 버튼의 클릭 이벤트를 제거하여 메모리 누수를 방지.
        ReadyButton->OnClicked.RemoveDynamic(this, &ThisClass::OnClickReady);
    }
    if (LeaveLobbyButton)
    {
        // LeaveLobby 버튼의 클릭 이벤트를 제거하여 메모리 누수를 방지.
        LeaveLobbyButton->OnClicked.RemoveDynamic(this, &ThisClass::OnClickLeaveLobby);
    }

    Super::NativeDestruct();
}

void UCatchLobbyWidget::SelectPolice()
{
	// 경찰 역할을 선택하는 함수 호출.
    SelectRole(ECIPlayerRole::Police);
}
void UCatchLobbyWidget::SelectThief()
{
	// 도둑 역할을 선택하는 함수 호출.
    SelectRole(ECIPlayerRole::Thief);
}
void UCatchLobbyWidget::OnClickReady()
{
    APlayerController* Controller = GetOwningPlayer();
    if (ACIPlayerState* PlayerState = Controller ? Controller->GetPlayerState<ACIPlayerState>() : nullptr)
    {
        if (!PlayerState->bLobbyReady)
        {
            // 플레이어의 준비 상태를 서버에 업데이트.
            PlayerState->ServerSetLobbyReady(true);
        }
        else
        {
            // 플레이어의 준비 상태를 서버에 업데이트.
            PlayerState->ServerSetLobbyReady(false);
        }
    }
}
void UCatchLobbyWidget::OnClickLeaveLobby()
{
    if (UGameInstance* Instance = GetGameInstance())
    {
        // 서버에서 접속을 종료하고 MainMenu로 이동하는 함수.
        Instance->ReturnToMainMenu();
    }
}

void UCatchLobbyWidget::SelectRole(ECIPlayerRole Role)
{
    APlayerController* PlayerController = GetOwningPlayer();
    ACIPlayerState* PlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;

    if (!PlayerState)
    {
        return;
    }

	// 서버에 선택한 역할을 전달하여 플레이어의 역할을 변경.
    PlayerState->ServerSelectRole(Role);
}

void UCatchLobbyWidget::RefreshLobby()
{
    // 게임 시작 타이머를 업데이트.
    RefreshCountdown();

    APlayerController* PlayerController = GetOwningPlayer();
    ACIPlayerState* CIPlayerState = PlayerController ? PlayerController->GetPlayerState<ACIPlayerState>() : nullptr;
    AGameStateBase* GameState = GetWorld()->GetGameState();
    const bool bPlayerInfoReady = IsValid(CIPlayerState) && GameState;

    if (PoliceButton)
    {
        PoliceButton->SetIsEnabled(bPlayerInfoReady && !CIPlayerState->bLobbyReady);
    }
    if (ThiefButton)
    {
        ThiefButton->SetIsEnabled(bPlayerInfoReady && !CIPlayerState->bLobbyReady);
    }
    if (LeaveLobbyButton)
    {
        LeaveLobbyButton->SetIsEnabled(bPlayerInfoReady && !CIPlayerState->bLobbyReady);
    }

    if (ReadyButton)
    {
        // 서버가 준비 완료를 확인하면 중복 클릭을 막는다.
        ReadyButton->SetIsEnabled(bPlayerInfoReady);
    }
    if (ReadyButtonLabel)
    {
		// 플레이어가 준비 버튼을 눌렀을 경우, Ready 버튼의 문자를 "준비 완료"로 변경.
        ReadyButtonLabel->SetText(bPlayerInfoReady && CIPlayerState->bLobbyReady ? NSLOCTEXT("CILobby", "Ready", "준비 완료") : NSLOCTEXT("CILobby", "NotReady", "Ready"));
    }

    if (StatusText)
    {
		// 서버 연결 상태를 표시하는 텍스트 블록에 현재 상태를 업데이트.
        StatusText->SetText(!bPlayerInfoReady ? NSLOCTEXT("CILobby", "Loading", "플레이어 정보를 불러오는 중...") :
            GetWorld()->GetNetMode() == NM_Standalone ? NSLOCTEXT("CILobby", "Preview", "로컬 대기방 미리보기") : NSLOCTEXT("CILobby", "Connected", "서버 연결됨"));
    }

	// 플레이어 컨트롤러, CIPlayerState, GameState가 유효하지 않으면 함수를 종료.
    if (!bPlayerInfoReady || !PlayerList)
    {
        return;
    }

    // 플레이 가능한 플레이어의 목록을 저장하는 배열.
    TArray<APlayerState*> Players;
    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
		// 플레이어 상태가 유효하고 비활성 상태가 아닌 경우 Players 배열에 추가.
        if (IsValid(PlayerState) && !PlayerState->IsInactive())
        {
            Players.Add(PlayerState);
        }
    }

	// 플레이어 목록을 정렬하여 CIPlayerState가 항상 맨 위에 오도록 설정.
    Players.Sort([CIPlayerState](const APlayerState& A, const APlayerState& B)
    {
        if (&A == &B) return false;
        if (&A == CIPlayerState) return true;
        if (&B == CIPlayerState) return false;
        return A.GetPlayerId() < B.GetPlayerId();
    });

	// 플레이어 목록의 변경을 확인하기 위한 Signature 문자열 생성.
    FString Signature;
	// 모든 플레이어를 순회하며 Signature 문자열에 플레이어 정보 추가.
    for (APlayerState* PlayerState : Players)
    {
        ACIPlayerState* CIPlayer = Cast<ACIPlayerState>(PlayerState);
        Signature += FString::Printf(
            TEXT("%s|%s|%d|%d;"),
			// PlayerState의 경로
            *PlayerState->GetPathName(),
            // 플레이어 이름
            *PlayerState->GetPlayerName(),
            // 플레이어 역할
            CIPlayer ? static_cast<int32>(CIPlayer->PreferredRole) : 0,
            // Ready 변경도 목록에 반영하여 모든 화면의 강조 색을 갱신.
            CIPlayer && CIPlayer->bLobbyReady ? 1 : 0
        );
    }

    // 플레이어 목록이 업데이트 전과 다른지 확인.
    if (LastRoster != Signature)
    {
        // 플레이어 목록을 업데이트 된 내용으로 변경.
        LastRoster = Signature;
        // 학습 필요.
        PlayerList->ClearChildren();

        // 모든 PlayerState를 순회.
        for (APlayerState* PlayerState : Players)
        {
            // Lobby UI 플레이어 목록에 보여질 플레이어 정보 UI를 생성.
            auto* RowWidget = CreateWidget<UCatchLobbyPlayerRowWidget>(PlayerController);
            // 플레이어 정보 UI에 플레이어 정보 업데이트.
            RowWidget->SetPlayerInfo(PlayerState, PlayerState == CIPlayerState);
            // 플레이어 정보 마지막 값 아래 여백.
            // (최대 플레이어가 4명인 경우, (0,0,0,14)를 적용)
            PlayerList->AddChildToVerticalBox(RowWidget)->SetPadding(FMargin(0,0,0,8));
        }

        UE_LOG(LogTemp, Display, TEXT("[Lobby] Players=%d CIPlayerState=%s Role=%d"), Players.Num(),
            *CIPlayerState->GetPlayerName(), static_cast<int32>(CIPlayerState->PreferredRole));
    }

    if (PlayerCount)
    {
		// Lobby UI의 PlayerCount 텍스트 블록에 현재 접속한 플레이어 수를 표시.
        PlayerCount->SetText(FText::Format(NSLOCTEXT("CILobby", "PlayerCount", "{0}명 접속"), FText::AsNumber(Players.Num())));
    }

    // 플레이어 역할이 경찰일 경우 true 저장.
    const bool bPolice = CIPlayerState->PreferredRole == ECIPlayerRole::Police;
	// 플레이어 역할이 도둑일 경우 true 저장.
    const bool bThief = CIPlayerState->PreferredRole == ECIPlayerRole::Thief;

    if (PoliceButtonLabel)
    {
		// bPolice를 확인해서 경찰 역할 선택 버튼 라벨을 업데이트.
        PoliceButtonLabel->SetText(bPolice ? NSLOCTEXT("CILobby", "Selected", "선택됨") : NSLOCTEXT("CILobby", "ChoosePolice", "경찰 선택"));
    }

    if (ThiefButtonLabel)
    {
		// bThief를 확인해서 도둑 역할 선택 버튼 라벨을 업데이트.
        ThiefButtonLabel->SetText(bThief ? NSLOCTEXT("CILobby", "Selected", "선택됨") : NSLOCTEXT("CILobby", "ChooseThief", "도둑 선택"));
    }

    if (PoliceCard)
    {
        CatchLobbyWidgetPrivate::StyleRoleCard(
            // 변경할 카드
            PoliceCard,
			// 카드 배경색
            FLinearColor(.015f, .04f, .07f, .98f),
			// 카드 외곽선 색상
            bPolice
			? CatchLobbyWidgetPrivate::Cyan     // 선택된 경우의 색상
			: FLinearColor(.10f, .22f, .30f, 1) // 선택되지 않은 경우의 색상
        );
    }

    if (ThiefCard)
    {
        CatchLobbyWidgetPrivate::StyleRoleCard(
			// 변경할 카드
            ThiefCard,
			// 카드 배경색
            FLinearColor(.055f, .035f, .018f, .98f),
			// 카드 외곽선 색상
            bThief
			? CatchLobbyWidgetPrivate::Gold     // 선택된 경우의 색상
			: FLinearColor(.27f, .19f, .09f, 1) // 선택되지 않은 경우의 색상
        );
    }

}

void UCatchLobbyWidget::RefreshCountdown()
{
	// 게임 시작 타이머 텍스트 블록이 존재하지 않으면 함수를 종료.
    if (!CountdownText)
    {
        return;
    }

    const ACIGameStateBase* LobbyState = GetWorld()->GetGameState<ACIGameStateBase>();
    const double Remaining = LobbyState ? LobbyState->GetRemainingTime() : 0.0;

	// LobbyState가 유효하지 않거나, 현재 게임 단계가 Countdown이 아니거나, 남은 시간이 0 이하인지 확인.
    if (!LobbyState || LobbyState->Phase != ECIMatchPhase::Countdown || Remaining <= 0.0)
    {
		// 게임 시작 타이머 텍스트 블록을 숨김.
        CountdownText->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

	// 남은 시간을 초 단위로 변환하고, 최소 1초에서 최대 10초 사이로 제한.
    const int32 Seconds = FMath::Clamp(FMath::CeilToInt(Remaining), 1, 10);
	// 게임 시작 타이머 텍스트 블록에 남은 시간을 표시.
    CountdownText->SetText(FText::AsNumber(Seconds));
    CountdownText->SetVisibility(ESlateVisibility::HitTestInvisible);
}
