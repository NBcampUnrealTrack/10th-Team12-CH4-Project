#include "UI/CIMatchHUD.h"
#include "UI/CIGameAudio.h"
#include "UI/CIOpeningPlaybackComponent.h"
#include "UI/CIInventoryPromptWidget.h"
#include "Interaction/CIInventoryComponent.h"
#include "Components/Image.h"
#include "UI/CIVaultWindow.h"
#include "Interaction/CIInteractionComponent.h"
#include "Interaction/CIInteractable.h"
#include "Interaction/CISearchFurniture.h"
#include "Interaction/CIHidingFurniture.h"
#include "Interaction/CIEscapeDoor.h"
#include "Engine/OverlapResult.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "InputAction.h"
#include "UObject/UnrealType.h"

#include "Blueprint/UserWidget.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "UI/CIMatchMenuWidget.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Components/ProgressBar.h"
#include "Components/Border.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/IConsoleManager.h"
#include "String/LexFromString.h"

namespace CIInventoryHUD
{
    FText ItemName(EItemType Item)
    {
        switch (Item)
        {
        case EItemType::Taser: return NSLOCTEXT("CIInventoryUI", "Taser", "테이저건");
        case EItemType::Detector: return NSLOCTEXT("CIInventoryUI", "Detector", "탐지기");
        case EItemType::Trap: return NSLOCTEXT("CIInventoryUI", "Trap", "덫");
        case EItemType::EnergyDrink: return NSLOCTEXT("CIInventoryUI", "Drink", "에너지 드링크");
        // 연막탄 제외됨. 다시 사용할 때 아래 코드 복구하면 됨
        // case EItemType::SmokeBomb: return NSLOCTEXT("CIInventoryUI", "Smoke", "연막탄");
        case EItemType::Key: return NSLOCTEXT("CIInventoryUI", "Key", "열쇠");
        default: return NSLOCTEXT("CIInventoryUI", "Empty", "비어 있음");
        }
    }
}

#if WITH_EDITOR
// PIE에서 UI 연결 확인할 때만 사용함. 실제 경기나 클라이언트에서는 아이템을 지급하지 않음
static FAutoConsoleCommandWithWorldAndArgs CIInventoryPreviewCommand(
    TEXT("ci.InventoryPreview"), TEXT("PIE host only: 0 use, 1 taser, 2 detector, 3 trap, 4 drink, 6 key."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (!World || World->WorldType != EWorldType::PIE || Args.Num() != 1) return;
        APlayerController* Controller = World->GetFirstPlayerController();
        APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
        UCIInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UCIInventoryComponent>() : nullptr;
        if (!Inventory || !Controller->IsLocalController() || !Controller->HasAuthority()) return;
        int32 Item = INDEX_NONE;
        if (!LexTryParseString(Item, *Args[0]) || Item < 0 || Item > 6) return;
        // 연막탄 테스트 지급은 비활성화함. 번호 5는 다른 아이템으로 재사용하지 않음
        if (Item == 5) return;
        if (Item == 0) Inventory->ServerUseItem(Pawn->GetActorForwardVector());
        else Inventory->TryAcquireItem(static_cast<EItemType>(Item));
        UE_LOG(LogTemp, Display, TEXT("[InventoryUI] Preview item=%d held=%d keys=%d"),
            Item, static_cast<int32>(Inventory->GetCurrentItem()), Inventory->GetKeyCount());
    }));
#endif

ACIMatchHUD::ACIMatchHUD()
{
    PrimaryActorTick.bCanEverTick = true;
    // 역할이랑 남은 시간 0.1초마다 확인
    PrimaryActorTick.TickInterval = 0.1f;

    static ConstructorHelpers::FClassFinder<UUserWidget> WidgetClass(
        TEXT("/Game/Chanho/UI/HUD/WBP_GameHUD"));
    HUDWidgetClass = WidgetClass.Class;
    static ConstructorHelpers::FClassFinder<UUserWidget> PromptClass(
        TEXT("/Game/Chanho/UI/HUD/WBP_InteractionPrompt"));
    VaultPromptClass = PromptClass.Class;

    // 기존 HUD 아이콘을 재사용함. 팀원 아이템 데이터는 수정하지 않음
    static ConstructorHelpers::FObjectFinder<UTexture2D> Taser(TEXT("/Game/Chanho/UI/HUD/Art/T_HUD_Taser"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Radar(TEXT("/Game/Chanho/UI/HUD/Art/T_HUD_Radar"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Trap(TEXT("/Game/Chanho/UI/HUD/Art/T_HUD_Trap"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Drink(TEXT("/Game/Chanho/UI/HUD/Art/T_HUD_Drink"));
    // 연막탄 제외됨. 다시 사용할 때 아래 코드 복구하면 됨
    // static ConstructorHelpers::FObjectFinder<UTexture2D> Smoke(TEXT("/Game/Chanho/UI/HUD/Art/T_HUD_Smoke"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> Key(TEXT("/Game/Chanho/UI/HUD/Art/T_HUD_Key"));
    ItemIcons.Add(EItemType::Key, Key.Object);
    ItemIcons.Add(EItemType::Taser, Taser.Object);
    ItemIcons.Add(EItemType::Detector, Radar.Object);
    ItemIcons.Add(EItemType::Trap, Trap.Object);
    ItemIcons.Add(EItemType::EnergyDrink, Drink.Object);
    // 연막탄 제외됨. 다시 사용할 때 아래 코드 복구하면 됨
    // ItemIcons.Add(EItemType::SmokeBomb, Smoke.Object);
}

void ACIMatchHUD::OnDetectorDirectionShown(FVector TargetLocation, float Duration)
{
    APlayerController* Controller = GetOwningPlayerController();
    const ACIPlayerState* DetectorPlayerState = Controller ? Controller->GetPlayerState<ACIPlayerState>() : nullptr;
    const ACIGameStateBase* Match = GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;
    // 소유 클라이언트의 경찰 HUD만 표시함. 도둑 화면이나 결과 연출에는 안 띄움
    if (!Controller || !Controller->IsLocalController() || !DetectorPlayerState || DetectorPlayerState->PlayerRole != ECIPlayerRole::Police ||
        !Match || Match->Phase != ECIMatchPhase::Chasing || bOpeningPresentation || bResultShown ||
        TargetLocation.ContainsNaN() || !FMath::IsFinite(Duration) || Duration <= 0.f) return;
    const APawn* PolicePawn = Controller->GetPawn();
    if (!PolicePawn) return;
    // 서버가 알려준 최신 좌표를 기억함. 경찰 자신의 이동은 매 프레임 방향 계산에 반영함
    DetectorTargetLocation = TargetLocation;
    DetectorPingDuration = Duration;
    DetectorPingStartedAt = GetWorld()->GetTimeSeconds();
}

void ACIMatchHUD::DrawHUD()
{
    Super::DrawHUD();
    // HUD Tick 간격과 별개로 매 프레임 그려서 파동이 부드럽게 퍼지도록 함
    DrawDetectorPing();
}

void ACIMatchHUD::DrawDetectorPing()
{
    if (DetectorPingStartedAt < 0.0 || !GetWorld()) return;
    APlayerController* Controller = GetOwningPlayerController();
    const ACIPlayerState* DetectorPlayerState = Controller ? Controller->GetPlayerState<ACIPlayerState>() : nullptr;
    const ACIGameStateBase* Match = GetWorld()->GetGameState<ACIGameStateBase>();
    const double Age = GetWorld()->GetTimeSeconds() - DetectorPingStartedAt;
    if (!Controller || !Controller->IsLocalController() || !DetectorPlayerState || DetectorPlayerState->PlayerRole != ECIPlayerRole::Police ||
        !Match || Match->Phase != ECIMatchPhase::Chasing || bOpeningPresentation || bResultShown ||
        Age < 0.0 || Age >= DetectorPingDuration)
    {
        DetectorPingStartedAt = -1.0;
        return;
    }
    if (!Canvas || MatchMenu || Canvas->SizeX < 240 || Canvas->SizeY < 180) return;
    const APawn* PolicePawn = Controller->GetPawn();
    if (!PolicePawn) return;
    // 파동의 중심은 경찰 몸을 따라감. 도둑 좌표나 화면 가장자리에는 아무것도 안 그림
    const FVector Origin = PolicePawn->GetActorLocation();
    const FVector DetectorDirection = (DetectorTargetLocation - Origin).GetSafeNormal2D();
    FVector2D Center, DirectionPoint;
    if (!Controller->ProjectWorldLocationToScreen(Origin, Center, true) ||
        !Controller->ProjectWorldLocationToScreen(Origin + DetectorDirection * 100.f, DirectionPoint, true)) return;
    const FVector2D Direction = (DirectionPoint - Center).GetSafeNormal();
    if (Direction.IsNearlyZero()) return;
    const float Scale = FMath::Clamp(Canvas->SizeY / 1080.f, .65f, 1.5f);
    const float Progress = static_cast<float>(Age / DetectorPingDuration);
    const float Fade = FMath::Clamp(static_cast<float>((DetectorPingDuration - Age) / .45), 0.f, 1.f);
    const float Heading = FMath::Atan2(Direction.Y, Direction.X);
    // 경찰 주변에서만 짧게 퍼지는 부채꼴 파동임. 도둑까지의 거리와 무관하게 크기는 같음
    constexpr int32 Segments = 24;
    const float HalfAngle = FMath::DegreesToRadians(40.f);
    for (int32 Wave = 0; Wave < 3; ++Wave)
    {
        const float Delay = Wave * .1f;
        if (Progress < Delay) continue;
        const float Radius = (38.f + (2 - Wave) * 16.f + Progress * 26.f) * Scale;
        const float Appear = FMath::Clamp((Progress - Delay) / .08f, 0.f, 1.f);
        for (int32 Segment = 0; Segment < Segments; ++Segment)
        {
            const float A = Heading - HalfAngle + 2.f * HalfAngle * Segment / Segments;
            const float B = Heading - HalfAngle + 2.f * HalfAngle * (Segment + 1) / Segments;
            const FVector2D From = Center + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Radius;
            const FVector2D To = Center + FVector2D(FMath::Cos(B), FMath::Sin(B)) * Radius;
            // 밝은 바닥에서도 보이도록 테두리를 함께 그림. 끝부분은 살짝 흐리게 처리함
            const float EdgeFade = FMath::Sin(PI * (Segment + .5f) / Segments);
            const float Alpha = Fade * Appear * (.35f + .65f * EdgeFade);
            DrawLine(From.X, From.Y, To.X, To.Y, FLinearColor(.02f, .015f, .02f, Alpha * .65f), 5.f * Scale);
            DrawLine(From.X, From.Y, To.X, To.Y, FLinearColor(1.f, .12f, .23f, Alpha), 3.f * Scale);
        }
    }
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

    // 컷신 중에는 위젯을 새로 만들거나 상호작용 안내를 다시 띄우지 않음
    if (bOpeningPresentation) return;

    // 로컬 플레이어 확인 후 위젯 생성은 한 번만 시도함
    if (!MenuInput)
    {
        // 기존 캐릭터 입력과 별개로 내 HUD에서 ESC만 받음
        MenuInput = NewObject<UInputComponent>(this);
        MenuInput->RegisterComponent();
        MenuInput->BindKey(EKeys::Escape, IE_Pressed, this, &ThisClass::OpenMatchMenu);
        Controller->PushInputComponent(MenuInput);
    }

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
            // 기존 HUD 에셋의 고정 문구도 번역 가능한 FText로 연결함
            if (UTextBlock* Caption = Cast<UTextBlock>(HUDWidget->GetWidgetFromName(TEXT("Txt_TimerCaption"))))
                Caption->SetText(NSLOCTEXT("CIMatchHUD", "TimeRemaining", "남은 시간"));
            HUDWidget->AddToPlayerScreen();
        }
    }

    UpdateInventoryBinding();
    RefreshInventoryView();
    if (InventoryPrompt && GetWorld()->GetTimeSeconds() >= InventoryNoticeUntil)
    {
        CloseInventoryPrompt();
    }
    UpdateVaultPrompt();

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
    ACIGameStateBase* GameState = GetWorld()->GetGameState<ACIGameStateBase>();
    UpdatePhaseAudio(GameState);
    // 결과 데이터가 컷신 RPC보다 먼저 도착해도 결과창이 연출을 덮지 않게 기다림
    const UCIOpeningPlaybackComponent* Playback = Controller->FindComponentByClass<UCIOpeningPlaybackComponent>();
    const bool bOutcomeReady = !GameState || !Playback ||
        ((GameState->EndReason != ECIMatchEndReason::FoundInHiding || Playback->HasFinishedHidingCapture()) &&
         (GameState->EndReason != ECIMatchEndReason::Escaped || Playback->HasFinishedEscape()) &&
         ((GameState->EndReason != ECIMatchEndReason::Arrested && GameState->EndReason != ECIMatchEndReason::TimeOver) || Playback->HasFinishedCapture()));
    // 승자와 내 역할이 모두 넘어온 뒤 결과창을 한 번만 띄움
    if (bOutcomeReady && !bResultShown && GameState && GameState->Phase == ECIMatchPhase::MatchEnd &&
        PlayerState && PlayerState->PlayerRole != ECIPlayerRole::None &&
        GameState->WinnerRole != ECIPlayerRole::None && GameState->EndReason != ECIMatchEndReason::None &&
        ShowMatchOverlay())
    {
        const bool bWon = PlayerState->PlayerRole == GameState->WinnerRole;
        FText Reason;
        switch (GameState->EndReason)
        {
        case ECIMatchEndReason::FoundInHiding: Reason = bWon
            ? NSLOCTEXT("CIMatch", "FoundThiefInHiding", "숨어 있던 도둑을 발견했습니다.")
            : NSLOCTEXT("CIMatch", "FoundInHiding", "은신 중 경찰에게 발견됐습니다."); break;
        case ECIMatchEndReason::Arrested: Reason = NSLOCTEXT("CIMatch", "Arrested", "도둑이 체포됐습니다."); break;
        case ECIMatchEndReason::Escaped: Reason = NSLOCTEXT("CIMatch", "Escaped", "도둑이 탈출했습니다."); break;
        case ECIMatchEndReason::TimeOver: Reason = NSLOCTEXT("CIMatch", "TimeOver", "제한 시간이 끝났습니다."); break;
        case ECIMatchEndReason::Disconnected: Reason = NSLOCTEXT("CIMatch", "Disconnected", "플레이어가 연결을 종료했습니다."); break;
        case ECIMatchEndReason::Forfeited: Reason = bWon
            ? NSLOCTEXT("CIMatch", "OpponentForfeit", "상대 플레이어가 포기했습니다.")
            : NSLOCTEXT("CIMatch", "SelfForfeit", "게임을 포기했습니다."); break;
        default: break;
        }
        bResultShown = true;
        CancelItemReplacement();
        CloseInventoryPrompt();
        MatchMenu->ShowResult(bWon, Reason);
    }

    const bool bTimedPhase = GameState &&
        (GameState->Phase == ECIMatchPhase::Countdown ||
            GameState->Phase == ECIMatchPhase::Hiding ||
            GameState->Phase == ECIMatchPhase::PreChase ||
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

void ACIMatchHUD::UpdateInventoryBinding()
{
    APlayerController* Controller = GetOwningPlayerController();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    UCIInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UCIInventoryComponent>() : nullptr;
    if (BoundInventory.Get() == Inventory && !BoundInventory.IsStale()) return;
    UnbindInventory();
    BoundInventory = Inventory;
    if (!Inventory) return;
    // 처음 연결할 때 이미 들고 있던 아이템에는 획득음이 나지 않도록 기준값을 맞춤
    LastKnownKeyCount = Inventory->GetKeyCount();
    LastKnownItem = Inventory->GetCurrentItem();
    // 탑다운 카메라 높이 대신 캐릭터 위치로 주변 소리의 거리를 계산함
    Controller->SetAudioListenerAttenuationOverride(Pawn->GetRootComponent(), FVector::ZeroVector);
    BoundInteraction = Pawn->FindComponentByClass<UCIInteractionComponent>();
    if (UCIInteractionComponent* Interaction = BoundInteraction.Get())
        Interaction->OnAlreadySearched.AddUniqueDynamic(this, &ThisClass::OnAlreadySearched);

    // 서버가 보낸 본인 인벤토리 이벤트만 구독함
    Inventory->OnItemChanged.AddUniqueDynamic(this, &ThisClass::OnInventoryItemChanged);
    Inventory->OnKeyCountChanged.AddUniqueDynamic(this, &ThisClass::OnInventoryKeysChanged);
    Inventory->OnReplaceRequested.AddUniqueDynamic(this, &ThisClass::OnItemReplaceRequested);
    Inventory->OnReplaceCancelled.AddUniqueDynamic(this, &ThisClass::OnItemReplaceCancelled);
    Inventory->OnAlreadyHave.AddUniqueDynamic(this, &ThisClass::OnAlreadyHaveItem);
    Inventory->OnDirectionShown.AddUniqueDynamic(this, &ThisClass::OnDetectorDirectionShown);
    Inventory->OnDetectorLocationUpdated.AddUniqueDynamic(this, &ThisClass::OnDetectorLocationUpdated);
    // 팀원 컴포넌트의 코드는 그대로 두고 로컬 표시용 디버그 설정만 잠시 바꿈
    if (FBoolProperty* Debug = FindFProperty<FBoolProperty>(Inventory->GetClass(), TEXT("bDrawDebugDirections")))
    {
        bSavedDetectorDebugSetting = true;
        bPreviousDetectorDebugDirections = Debug->GetPropertyValue_InContainer(Inventory);
        Debug->SetPropertyValue_InContainer(Inventory, false);
    }
    // 이벤트 연결 전에 복제된 값도 처음부터 표시함
    RefreshInventoryView();
}

void ACIMatchHUD::UnbindInventory()
{
    DetectorPingStartedAt = -1.0;
    CancelItemReplacement();
    CloseInventoryPrompt();
    if (UCIInventoryComponent* Inventory = BoundInventory.Get())
    {
        Inventory->OnItemChanged.RemoveDynamic(this, &ThisClass::OnInventoryItemChanged);
        Inventory->OnKeyCountChanged.RemoveDynamic(this, &ThisClass::OnInventoryKeysChanged);
        Inventory->OnReplaceRequested.RemoveDynamic(this, &ThisClass::OnItemReplaceRequested);
        Inventory->OnReplaceCancelled.RemoveDynamic(this, &ThisClass::OnItemReplaceCancelled);
        Inventory->OnAlreadyHave.RemoveDynamic(this, &ThisClass::OnAlreadyHaveItem);
        Inventory->OnDirectionShown.RemoveDynamic(this, &ThisClass::OnDetectorDirectionShown);
        Inventory->OnDetectorLocationUpdated.RemoveDynamic(this, &ThisClass::OnDetectorLocationUpdated);
        if (bSavedDetectorDebugSetting)
            if (FBoolProperty* Debug = FindFProperty<FBoolProperty>(Inventory->GetClass(), TEXT("bDrawDebugDirections")))
                Debug->SetPropertyValue_InContainer(Inventory, bPreviousDetectorDebugDirections);
    }
    if (UCIInteractionComponent* Interaction = BoundInteraction.Get())
        Interaction->OnAlreadySearched.RemoveDynamic(this, &ThisClass::OnAlreadySearched);
    bSavedDetectorDebugSetting = false;
    BoundInteraction.Reset();
    LastKnownKeyCount = 0;
    LastKnownItem = EItemType::None;
    if (APlayerController* Controller = GetOwningPlayerController())
        Controller->ClearAudioListenerAttenuationOverride();
    BoundInventory.Reset();
}

void ACIMatchHUD::RefreshInventoryView()
{
    if (!RoleSwitcher) return;
    const UCIInventoryComponent* Inventory = BoundInventory.Get();
    const EItemType Item = Inventory ? Inventory->GetCurrentItem() : EItemType::None;
    const auto SetText = [](UUserWidget* Widget, const TCHAR* Name, const FText& Value)
        {
            if (UTextBlock* Text = Cast<UTextBlock>(Widget->GetWidgetFromName(Name))) Text->SetText(Value);
        };
    // 두 역할 모두 기존 한 칸을 사용함. 열쇠는 슬롯과 따로 표시함
    for (int32 Index = 0; Index < RoleSwitcher->GetChildrenCount(); ++Index)
    {
        UUserWidget* RoleHUD = Cast<UUserWidget>(RoleSwitcher->GetChildAt(Index));
        if (!RoleHUD) continue;
        const bool bPolice = Index == 0;
        SetText(RoleHUD, TEXT("Txt_RoleCaption"), bPolice ? NSLOCTEXT("CILobby", "Police", "경찰") : NSLOCTEXT("CILobby", "Thief", "도둑"));
        SetText(RoleHUD, bPolice ? TEXT("Txt_EquipmentCaption") : TEXT("Txt_InventoryCaption"), NSLOCTEXT("CIMatchHUD", "UseItem", "Ctrl · 사용"));
        SetText(RoleHUD, bPolice ? TEXT("Txt_TaserLabel") : TEXT("Txt_EnergyDrinkLabel"), CIInventoryHUD::ItemName(Item));
        SetText(RoleHUD, bPolice ? TEXT("Txt_TaserCount") : TEXT("Txt_EnergyDrinkCount"),
            Item == EItemType::None ? FText::GetEmpty() : FText::FromString(TEXT("x1")));
        if (UImage* Icon = Cast<UImage>(RoleHUD->GetWidgetFromName(bPolice ? TEXT("Img_Taser") : TEXT("Img_EnergyDrink"))))
        {
            UTexture2D* Texture = ItemIcons.FindRef(Item);
            Icon->SetBrushFromTexture(Texture, false);
            Icon->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
        // 디자인용 준비 표시가 실제 상태처럼 보이지 않게 숨김
        if (UWidget* State = RoleHUD->GetWidgetFromName(TEXT("Txt_TaserState"))) State->SetVisibility(ESlateVisibility::Collapsed);
        const ACIGameStateBase* TeamGameState =
            GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;
        // 주말에 작업하면서 수정함 (박성빈) 내용:인벤토리의 열쇠 개수를 ㄱ개인이 아닌 팀으로 교체하는 작업
        SetText(
            RoleHUD,
            TEXT("Txt_KeyCount"),
            FText::FromString(FString::Printf(
                TEXT("%d / %d"),
                TeamGameState ? TeamGameState->CollectedKeys : 0,
                TeamGameState ? TeamGameState->RequiredKeys : RequiredKeyCount
            ))
        );
    }
}

void ACIMatchHUD::OnInventoryItemChanged(EItemType NewItem)
{
    // 값을 덮어쓰기 전에 사용한 아이템을 기억함. 현재 인벤토리는 사용할 때만 None으로 바뀜
    const EItemType UsedItem = LastKnownItem;
    const bool bUsed = NewItem == EItemType::None && UsedItem != EItemType::None;
    const bool bAcquired = NewItem != EItemType::None && NewItem != LastKnownItem;
    LastKnownItem = NewItem;
    RefreshInventoryView();
    // 본인 인벤토리의 실제 획득/교체 완료에만 반응함. 교체 질문에는 소리 안 냄
    if (bAcquired && !bResultShown) UCIGameAudio::PlayItemAcquired(this);
    // 초기 연결과 교체는 사용으로 보지 않음. 내 슬롯의 실제 소비에만 한 번 재생함
    if (bUsed && !bResultShown && !bOpeningPresentation) UCIGameAudio::PlayItemUsed(this, UsedItem);
}
void ACIMatchHUD::OnInventoryKeysChanged(int32 NewCount)
{
    // 개수가 늘었을 때만 획득으로 봄. 같은 값이 다시 와도 알림과 소리가 반복되지 않음
    const bool bAcquired = NewCount > LastKnownKeyCount;
    LastKnownKeyCount = NewCount;
    RefreshInventoryView();
    if (bAcquired)
    {
        ShowInventoryNotice(NSLOCTEXT("CIInventoryUI", "KeyFound", "열쇠를 찾았습니다."), 2.f, true);
        if (!bResultShown) UCIGameAudio::PlayKeyAcquired(this);
    }
}

bool ACIMatchHUD::CreateInventoryPrompt()
{
    if (InventoryPrompt) return true;
    InventoryPrompt = CreateWidget<UCIInventoryPromptWidget>(GetOwningPlayerController());
    if (!InventoryPrompt || !InventoryPrompt->AddToPlayerScreen(20))
    {
        InventoryPrompt = nullptr;
        return false;
    }
    return true;
}

void ACIMatchHUD::OnItemReplaceRequested(EItemType NewItem, EItemType OldItem)
{
    if (bResultShown)
    {
        if (UCIInventoryComponent* Inventory = BoundInventory.Get()) Inventory->ServerRespondReplace(false);
        return;
    }
    // 팝업이나 입력 모드 변경 없이 기존 가운데 상호작용 안내를 씀
    CloseInventoryPrompt();
    UpdateVaultPrompt();
}

void ACIMatchHUD::CancelItemReplacement()
{
    // 폰이 바뀌거나 경기가 끝날 때 남은 가구 잠금도 풀어줌
    if (UCIInventoryComponent* Inventory = BoundInventory.Get(); Inventory && Inventory->IsAwaitingReplacement())
        Inventory->ServerRespondReplace(false);
}

void ACIMatchHUD::OnItemReplaceCancelled()
{
    if (VaultPrompt) VaultPrompt->SetVisibility(ESlateVisibility::Collapsed);
}

void ACIMatchHUD::OnAlreadyHaveItem(EItemType Item)
{
    ShowInventoryNotice(FText::Format(NSLOCTEXT("CIInventoryUI", "AlreadyHave", "이미 {0}을(를) 가지고 있습니다."), CIInventoryHUD::ItemName(Item)), 2.5f);
}

void ACIMatchHUD::OnAlreadySearched()
{
    ShowInventoryNotice(NSLOCTEXT("CIInventoryUI", "AlreadySearched", "이미 수색한 가구입니다."), 1.5f);
}

void ACIMatchHUD::ShowInventoryNotice(const FText& Message, float Duration, bool bKey)
{
    if (bResultShown || !CreateInventoryPrompt()) return;
    // 알림만 바꾸고 입력이나 인벤토리 상태는 건드리지 않음
    InventoryPrompt->ShowNotice(Message, bKey ? ItemIcons.FindRef(EItemType::Key) : nullptr);
    // 새 알림이 오면 표시 종료 시각을 다시 잡음. 이동과 상호작용 입력은 그대로 둠
    InventoryNoticeUntil = GetWorld()->GetTimeSeconds() + Duration;
}

void ACIMatchHUD::CloseInventoryPrompt()
{
    if (!InventoryPrompt) return;
    InventoryPrompt->RemoveFromParent();
    InventoryPrompt = nullptr;
}

bool ACIMatchHUD::UpdateReplacementPrompt()
{
    const UCIInventoryComponent* Inventory = BoundInventory.Get();
    if (!Inventory || !Inventory->IsAwaitingReplacement()) return false;
    APlayerController* Controller = GetOwningPlayerController();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    const UCIInteractionComponent* Interaction = Pawn ? Pawn->FindComponentByClass<UCIInteractionComponent>() : nullptr;
    if (!Interaction || MatchMenu || bResultShown || Controller->IsMoveInputIgnored()) return true;
    // 떠나는 순간 안내는 바로 숨김. 실제 취소와 가구 잠금 해제는 서버에서 함
    if (AActor* Source = Inventory->GetReplacementSource(); Source && !Interaction->IsActorInInteractRange(Source)) return true;
    const EItemType Item = Inventory->GetReplacementItem();
    const bool bUseRo = Item == EItemType::EnergyDrink || Item == EItemType::Detector;
    ShowInteractionAction(FText::Format(bUseRo
        ? NSLOCTEXT("CIInventoryUI", "ReplaceWithRo", "{0}로 교체")
        : NSLOCTEXT("CIInventoryUI", "ReplaceWithEuro", "{0}으로 교체"), CIInventoryHUD::ItemName(Item)));
    return true;
}

void ACIMatchHUD::UpdateVaultPrompt()
{
    if (VaultPrompt) VaultPrompt->SetVisibility(ESlateVisibility::Collapsed);
    if (UpdateEscapeHoldPrompt()) return;
    if (UpdateReplacementPrompt()) return;
    if (UpdateFurniturePrompt()) return;

    APlayerController* Controller = GetOwningPlayerController();
    const ACIPlayerState* State = Controller ? Controller->GetPlayerState<ACIPlayerState>() : nullptr;
    ACharacter* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
    if (!State || State->PlayerRole != ECIPlayerRole::Thief || !Character ||
        MatchMenu || bResultShown || Controller->IsMoveInputIgnored()) return;

    // 팀원 캐릭터에 지정된 액션을 읽기만 함. 입력이나 넘기 동작은 여기서 실행하지 않음
    const FObjectProperty* ActionProperty = FindFProperty<FObjectProperty>(Character->GetClass(), TEXT("VaultAction"));
    const UInputAction* Action = ActionProperty
        ? Cast<UInputAction>(ActionProperty->GetObjectPropertyValue_InContainer(Character)) : nullptr;
    const ULocalPlayer* LocalPlayer = Controller->GetLocalPlayer();
    const UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer
        ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (!Action || !Input) return;

    // 키 이름을 고정하지 않고 현재 적용된 매핑에서 가져옴
    const TArray<FKey> Keys = Input->QueryKeysMappedToAction(Action);
    FKey DisplayKey;
    for (const FKey& Key : Keys)
    {
        if (Key.IsValid() && !Key.IsGamepadKey()) { DisplayKey = Key; break; }
    }
    if (!DisplayKey.IsValid()) return;

    // 허리 높이에서 앞쪽을 확인함. 중간에 다른 벽이 있으면 창문 안내가 뜨지 않음
    const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
    FVector Start = Character->GetActorLocation();
    Start.Z -= Capsule->GetScaledCapsuleHalfHeight() - 45.0f;
    FHitResult Hit;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(VaultHUD), false, Character);
    GetWorld()->SweepSingleByChannel(Hit, Start, Start + Character->GetActorForwardVector() * 175.0f,
        FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(20.0f), Params);
    const ACIVaultWindow* Window = Cast<ACIVaultWindow>(Hit.GetActor());
    if (!Window || FMath::Abs(FVector::DotProduct(Window->GetActorRightVector(), Hit.ImpactNormal)) < 0.65f) return;
    if (!Window->IsWithinVaultRange(Character))
    {
        return;
    }

    // 기존 창문의 착지 검사와 같이 반대편 공간이 막혔으면 안내도 숨김
    const FVector Across = Window->GetActorRightVector();
    const double Side = FVector::DotProduct(Character->GetActorLocation() - Window->GetActorLocation(), Across);
    FVector Destination = Window->GetActorLocation() + Across * (Side >= 0.0 ? -125.0 : 125.0);
    Destination.Z = Character->GetActorLocation().Z;
    if (GetWorld()->OverlapBlockingTestByProfile(Destination, Capsule->GetComponentQuat(),
        Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(), Params)) return;

    ShowContextPrompt(DisplayKey.GetDisplayName(), NSLOCTEXT("CIMatchHUD", "VaultAction", "벽 넘기"));
}

bool ACIMatchHUD::UpdateFurniturePrompt()
{
    APlayerController* Controller = GetOwningPlayerController();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    const ACIPlayerState* State = Controller ? Controller->GetPlayerState<ACIPlayerState>() : nullptr;
    const UCIInteractionComponent* Interaction = Pawn ? Pawn->FindComponentByClass<UCIInteractionComponent>() : nullptr;
    if (!Pawn || !State || State->PlayerRole == ECIPlayerRole::None || !Interaction || MatchMenu || bResultShown) return false;

    // 원본 컴포넌트의 설정을 읽기만 함. 실제 F 입력과 RPC는 팀원 코드가 처리함
    const FFloatProperty* RangeProperty = FindFProperty<FFloatProperty>(Interaction->GetClass(), TEXT("InteractRange"));
    const FByteProperty* ChannelProperty = FindFProperty<FByteProperty>(Interaction->GetClass(), TEXT("InteractChannel"));
    // 수색 방향도 서버 컴포넌트에 지정된 값을 읽음. 팀원이 각도를 바꾸면 안내에도 같이 반영됨
    const FFloatProperty* AngleProperty = FindFProperty<FFloatProperty>(Interaction->GetClass(), TEXT("SearchHalfAngle"));
    if (!RangeProperty || !ChannelProperty || !AngleProperty) return false;
    const FVector Origin = Pawn->GetActorLocation();
    const FVector Forward = Pawn->GetActorForwardVector().GetSafeNormal2D();
    const float MinDot = FMath::Cos(FMath::DegreesToRadians(AngleProperty->GetPropertyValue_InContainer(Interaction)));
    const float Range = RangeProperty->GetPropertyValue_InContainer(Interaction);
    const ECollisionChannel Channel = static_cast<ECollisionChannel>(ChannelProperty->GetPropertyValue_InContainer(Interaction));
    TArray<FOverlapResult> Overlaps;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(FurnitureHUD), false, Pawn);
    GetWorld()->OverlapMultiByChannel(Overlaps, Pawn->GetActorLocation(), FQuat::Identity,
        Channel, FCollisionShape::MakeSphere(Range), Params);

    // 서버와 같은 후보를 같은 거리 기준으로 고름. 방향에서 탈락한 가구가 다른 안내를 가리지 않게 함
    AActor* Best = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    TSet<AActor*> CheckedActors;
    for (const FOverlapResult& Result : Overlaps)
    {
        AActor* Candidate = Result.GetActor();
        if (!IsValid(Candidate) || CheckedActors.Contains(Candidate)) continue;
        CheckedActors.Add(Candidate);
        const ICIInteractable* Interactable = Cast<ICIInteractable>(Candidate);
        if (!Interactable) continue;
        if (const ACISearchFurniture* Search = Cast<ACISearchFurniture>(Candidate))
        {
            // 완료 가구도 거리 비교에 넣어서 뒤쪽 가구의 수색 안내가 대신 뜨지 않게 함
            const FVector ToTarget = (Candidate->GetActorLocation() - Origin).GetSafeNormal2D();
            // 은신/탈출에는 이 각도 조건을 추가하지 않음. 수색에만 서버와 동일하게 적용함
            if (!ToTarget.IsNearlyZero() && !Forward.IsNearlyZero() &&
                FVector::DotProduct(Forward, ToTarget) < MinDot) continue;
        }
        const ACISearchFurniture* Search = Cast<ACISearchFurniture>(Candidate);
        if (!(Search && Search->WasSearchedBy(Pawn)) && !Interactable->CanInteract(Pawn)) continue;
        const double Distance = FVector::DistSquared(Origin, Candidate->GetActorLocation());
        if (Distance < BestDistance) { BestDistance = Distance; Best = Candidate; }
    }

    // 이미 확인한 가구 앞에서는 F 수색을 숨김. 다시 누르면 서버가 완료 알림을 보냄
    if (const ACISearchFurniture* Search = Cast<ACISearchFurniture>(Best);
        Search && Search->WasSearchedBy(Pawn)) return false;

    FText ActionText;
    if (const ACIEscapeDoor* Door = Cast<ACIEscapeDoor>(Best); Door && !Controller->IsMoveInputIgnored())
    {
        // 경찰/열쇠 부족/준비 단계/비활성 출입구는 CanInteract에서 이미 걸러짐
        return ShowEscapePrompt(Door->GetEscapeHoldDuration(), false, Door->GetEscapeHoldDuration());
    }
    else if (const ACIHidingFurniture* Hiding = Cast<ACIHidingFurniture>(Best))
    {
        // 본인이 숨은 경우에만 나오기로 표시함. 경찰에게 안에 누가 있는지는 알려주지 않음
        const FObjectProperty* HiderProperty = FindFProperty<FObjectProperty>(Hiding->GetClass(), TEXT("HiddenActor"));
        const bool bInside = HiderProperty && HiderProperty->GetObjectPropertyValue_InContainer(Hiding) == Pawn;
        if (Controller->IsMoveInputIgnored() && !bInside) return false;
        ActionText = bInside ? NSLOCTEXT("CIMatchHUD", "LeaveHiding", "나오기")
            : State->PlayerRole == ECIPlayerRole::Police ? NSLOCTEXT("CIMatchHUD", "CheckHiding", "확인")
            : NSLOCTEXT("CIMatchHUD", "EnterHiding", "은신");
    }
    else if (Cast<ACISearchFurniture>(Best) && !Controller->IsMoveInputIgnored())
    {
        ActionText = NSLOCTEXT("CIMatchHUD", "SearchFurniture", "수색");
    }
    else return false;

    return ShowInteractionAction(ActionText);
}

bool ACIMatchHUD::ShowInteractionAction(const FText& ActionText)
{
    APlayerController* Controller = GetOwningPlayerController();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    if (!Pawn) return false;
    const FObjectProperty* ActionProperty = FindFProperty<FObjectProperty>(Pawn->GetClass(), TEXT("InteractAction"));
    const UInputAction* InputAction = ActionProperty ? Cast<UInputAction>(ActionProperty->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
    const ULocalPlayer* LocalPlayer = Controller->GetLocalPlayer();
    const UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (!Input || !InputAction) return false;
    for (const FKey& Key : Input->QueryKeysMappedToAction(InputAction))
    {
        if (Key.IsValid() && !Key.IsGamepadKey())
        {
            ShowContextPrompt(Key.GetDisplayName(), ActionText);
            return true;
        }
    }
    return false;
}

void ACIMatchHUD::ShowContextPrompt(const FText& Key, const FText& Action)
{
    if (!VaultPrompt && VaultPromptClass)
    {
        VaultPrompt = CreateWidget<UUserWidget>(GetOwningPlayerController(), VaultPromptClass);
        if (VaultPrompt) VaultPrompt->AddToPlayerScreen(1);
    }
    if (!VaultPrompt) return;

    UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(VaultPrompt->GetWidgetFromName(TEXT("StateSwitcher")));
    UWidget* SearchState = VaultPrompt->GetWidgetFromName(TEXT("State_Search"));
    UTextBlock* KeyText = Cast<UTextBlock>(VaultPrompt->GetWidgetFromName(TEXT("Txt_Key_Search")));
    UTextBlock* ActionText = Cast<UTextBlock>(VaultPrompt->GetWidgetFromName(TEXT("Txt_Action_Search")));
    if (!Switcher || !SearchState || !KeyText || !ActionText) return;

    Switcher->SetActiveWidget(SearchState);
    // 키와 동작을 한 텍스트로 묶어서 긴 키 이름도 겹치지 않게 함
    KeyText->SetVisibility(ESlateVisibility::Collapsed);
    ActionText->SetAutoWrapText(false);
    ActionText->SetText(FText::Format(NSLOCTEXT("CIMatchHUD", "ContextAction", "[{0}] {1}"), Key, Action));
    VaultPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void ACIMatchHUD::OpenMatchMenu()
{
    if (bOpeningPresentation) return;
    if (!bResultShown && !MatchMenu && ShowMatchOverlay())
    {
        MatchMenu->ShowMenu();
    }
}

bool ACIMatchHUD::ShowMatchOverlay()
{
    if (MatchMenu)
    {
        return true;
    }

    APlayerController* Controller = GetOwningPlayerController();
    MatchMenu = CreateWidget<UCIMatchMenuWidget>(Controller, UCIMatchMenuWidget::StaticClass());
    if (!MatchMenu || !MatchMenu->AddToPlayerScreen(50))
    {
        MatchMenu = nullptr;
        return false;
    }

    // 일시정지 없이 내 입력만 메뉴로 넘김
    bPreviousCursor = Controller->bShowMouseCursor;
    Controller->bShowMouseCursor = true;
    Controller->SetIgnoreMoveInput(true);
    Controller->SetIgnoreLookInput(true);
    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(MatchMenu->TakeWidget());
    Controller->SetInputMode(InputMode);
    return true;
}

void ACIMatchHUD::CloseMatchMenu()
{
    if (!MatchMenu || bResultShown)
    {
        return;
    }

    MatchMenu->RemoveFromParent();
    MatchMenu = nullptr;
    if (APlayerController* Controller = GetOwningPlayerController())
    {
        Controller->SetIgnoreMoveInput(false);
        Controller->SetIgnoreLookInput(false);
        Controller->bShowMouseCursor = bPreviousCursor;
        Controller->SetInputMode(FInputModeGameOnly());
    }
}

void ACIMatchHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UnbindInventory();
    // HUD 사라질 때 화면에 붙인 위젯도 제거함
    if (HUDWidget)
    {
        HUDWidget->RemoveFromParent();
    }
    if (VaultPrompt)
    {
        VaultPrompt->RemoveFromParent();
        VaultPrompt = nullptr;
    }
    bResultShown = false;
    CloseMatchMenu();
    if (APlayerController* Controller = GetOwningPlayerController(); Controller && MenuInput)
    {
        Controller->PopInputComponent(MenuInput);
    }
    Super::EndPlay(EndPlayReason);
}

void ACIMatchHUD::UpdatePhaseAudio(ACIGameStateBase* State)
{
    if (AudioGameState.Get() != State)
    {
        // 처음 받은 단계는 기준으로만 저장함. 늦게 접속해도 지나간 시작음은 안 남
        AudioGameState = State;
        LastAudioPhase = State ? State->Phase : ECIMatchPhase::WaitingForPlayers;
        return;
    }
    if (!State || State->Phase == LastAudioPhase) return;
    // Tick마다 확인해도 실제 단계가 바뀐 순간만 재생함. HUD 입력이나 게임 진행은 건드리지 않음
    LastAudioPhase = State->Phase;
    if (LastAudioPhase == ECIMatchPhase::PreChase)
        UCIGameAudio::PlayBlackout(this);
    else if (LastAudioPhase == ECIMatchPhase::Chasing)
        UCIGameAudio::PlayChaseStarted(this);
}

void ACIMatchHUD::SetOpeningPresentation(bool bHideOpeningHUD)
{
    // 컷신 컴포넌트가 매 프레임 확인하므로 실제 상태가 바뀔 때만 처리함
    if (bOpeningPresentation == bHideOpeningHUD) return;
    bOpeningPresentation = bHideOpeningHUD;
    if (bHideOpeningHUD) DetectorPingStartedAt = -1.0;
    if (HUDWidget) HUDWidget->SetVisibility(bHideOpeningHUD ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    // 안내 문구는 복귀 즉시 되살리지 않고 다음 HUD 갱신에서 현재 대상을 다시 확인함
    if (VaultPrompt) VaultPrompt->SetVisibility(ESlateVisibility::Collapsed);
    if (InventoryPrompt) InventoryPrompt->SetVisibility(ESlateVisibility::Collapsed);
}

bool ACIMatchHUD::UpdateEscapeHoldPrompt()
{
    APlayerController* Controller = GetOwningPlayerController();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    const UCIInteractionComponent* Interaction = Pawn ? Pawn->FindComponentByClass<UCIInteractionComponent>() : nullptr;
    // 탈출 애니메이션에서 이동을 잠가도 서버가 승인한 진행 바는 계속 보여줌
    if (!Interaction || MatchMenu || bResultShown) return false;
    float Remaining = 0.f, Duration = 0.f;
    return Interaction->GetEscapeHoldUI(Remaining, Duration) && ShowEscapePrompt(Duration, true, Remaining);
}

bool ACIMatchHUD::ShowEscapePrompt(float Duration, bool bHolding, float Remaining)
{
    // 기존 키 매핑 읽기와 위젯 생성을 그대로 재사용함
    if (!ShowInteractionAction(NSLOCTEXT("CIMatchHUD", "EscapeDoor", "탈출")) || !VaultPrompt) return false;
    const FString Suffix = bHolding ? TEXT("ExitProgress") : TEXT("ExitReady");
    UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(VaultPrompt->GetWidgetFromName(TEXT("StateSwitcher")));
    UWidget* State = VaultPrompt->GetWidgetFromName(*FString::Printf(TEXT("State_%s"), *Suffix));
    UTextBlock* Action = Cast<UTextBlock>(VaultPrompt->GetWidgetFromName(*FString::Printf(TEXT("Txt_Action_%s"), *Suffix)));
    UTextBlock* Hint = Cast<UTextBlock>(VaultPrompt->GetWidgetFromName(*FString::Printf(TEXT("Txt_Hold_%s"), *Suffix)));
    UTextBlock* Source = Cast<UTextBlock>(VaultPrompt->GetWidgetFromName(TEXT("Txt_Action_Search")));
    if (!Switcher || !State || !Action || !Hint || !Source) return false;
    Switcher->SetActiveWidget(State);
    // 키와 동작은 한 줄로 표시해서 글자가 겹치지 않게 함. 안내 배경은 투명하게 둠
    if (UWidget* Key = VaultPrompt->GetWidgetFromName(*FString::Printf(TEXT("Keycap_%s"), *Suffix)))
        Key->SetVisibility(ESlateVisibility::Collapsed);
    if (UBorder* Panel = Cast<UBorder>(VaultPrompt->GetWidgetFromName(*FString::Printf(TEXT("Panel_%s"), *Suffix))))
        Panel->SetBrushColor(FLinearColor::Transparent);
    Action->SetText(Source->GetText());
    FNumberFormattingOptions WholeSeconds;
    WholeSeconds.SetMaximumFractionalDigits(1);
    const FText HoldHint = FText::Format(NSLOCTEXT("CIMatchHUD", "EscapeHoldHint", "{0}초간 눌러주세요!"),
        FText::AsNumber(Duration, &WholeSeconds));
    if (bHolding)
    {
        FNumberFormattingOptions Tenths;
        Tenths.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
        Hint->SetText(FText::Format(NSLOCTEXT("CIMatchHUD", "EscapeHoldRemaining", "{0}  ·  {1}초 남음"),
            HoldHint, FText::AsNumber(Remaining, &Tenths)));
    }
    else Hint->SetText(HoldHint);
    // 남은 시간이 줄어드는 방식임. 바가 비어도 성공 판정은 서버 응답을 기다림
    if (UProgressBar* Bar = Cast<UProgressBar>(VaultPrompt->GetWidgetFromName(TEXT("PB_ExitHold"))))
    {
        Bar->SetPercent(Duration > 0.f ? FMath::Clamp(Remaining / Duration, 0.f, 1.f) : 0.f);
        Bar->SetFillColorAndOpacity(FLinearColor(.95f, .28f, .38f, 1.f));
    }
    return true;
}

void ACIMatchHUD::OnDetectorLocationUpdated(FVector TargetLocation, bool bTracking)
{
    if (!bTracking)
    {
        DetectorPingStartedAt = -1.0;
        return;
    }
    // 갱신이 도착해도 탐지 지속시간이나 파동 애니메이션을 새로 시작하지 않음
    if (DetectorPingStartedAt >= 0.0 && !TargetLocation.ContainsNaN()) DetectorTargetLocation = TargetLocation;
}
