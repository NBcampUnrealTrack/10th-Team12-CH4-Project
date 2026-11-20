#pragma once

#include "GameFramework/HUD.h"
#include "Interaction/CIItemTypes.h"
#include "GameMode/CITypes.h"
#include "CIMatchHUD.generated.h"

class UUserWidget;
class ACIGameStateBase;
class UCIMatchMenuWidget;
class UInputComponent;
class UTextBlock;
class UWidgetSwitcher;
class UCIInventoryComponent;
class UCIInteractionComponent;
class UCIInventoryPromptWidget;

// 내 역할이랑 경기 남은 시간을 보여주는 HUD
UCLASS()
class CATCH_IT_API ACIMatchHUD : public AHUD
{
    GENERATED_BODY()

public:
    ACIMatchHUD();
    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void CloseMatchMenu();
    // 컷신 중에는 게임 HUD와 상호작용 안내를 가림
    void SetOpeningPresentation(bool bHideOpeningHUD);

private:
    // 사용 순간의 도둑 방향만 저장함. 위치나 거리는 화면에 표시하지 않음
    UFUNCTION()
    void OnDetectorDirectionShown(FVector TargetLocation, float Duration);
    void DrawDetectorPing();
    UFUNCTION()
    void OnDetectorLocationUpdated(FVector TargetLocation, bool bTracking);
    FVector DetectorTargetLocation = FVector::ZeroVector;
    double DetectorPingStartedAt = -1.0;
    float DetectorPingDuration = 0.f;
    // 파동 표시가 연결된 동안 기존 테스트용 직선만 끄고, 연결 해제 시 원래 값으로 돌림
    bool bSavedDetectorDebugSetting = false;
    bool bPreviousDetectorDebugDirections = false;

    // 서버에서 복제된 단계만 읽음. 준비 시간이나 실제 정전 처리는 바꾸지 않음
    void UpdatePhaseAudio(ACIGameStateBase* State);
    TWeakObjectPtr<ACIGameStateBase> AudioGameState;
    ECIMatchPhase LastAudioPhase = ECIMatchPhase::WaitingForPlayers;

    // 폰이 바뀌면 이전 인벤토리 이벤트를 끊고 새 폰에 연결함
    void UpdateInventoryBinding();
    void UnbindInventory();
    void RefreshInventoryView();
    void CancelItemReplacement();
    bool UpdateReplacementPrompt();
    bool ShowInteractionAction(const FText& Action);
    void CloseInventoryPrompt();
    bool CreateInventoryPrompt();

    UFUNCTION()
    void OnInventoryItemChanged(EItemType NewItem);
    UFUNCTION()
    void OnInventoryKeysChanged(int32 NewCount);
    UFUNCTION()
    void OnItemReplaceRequested(EItemType NewItem, EItemType OldItem);
    UFUNCTION()
    void OnItemReplaceCancelled();
    UFUNCTION()
    void OnAlreadyHaveItem(EItemType Item);
    UFUNCTION()
    void OnAlreadySearched();
    void ShowInventoryNotice(const FText& Message, float Duration, bool bKey = false);

    // 처음 복제된 열쇠는 획득 알림 없이 표시하고, 이후 증가분만 알림 띄움
    int32 LastKnownKeyCount = 0;
    // 사용해서 빈 칸이 되거나 같은 값이 다시 복제됐을 때는 획득음 안 냄
    EItemType LastKnownItem = EItemType::None;
    UPROPERTY(Transient)
    TWeakObjectPtr<UCIInteractionComponent> BoundInteraction;

    UPROPERTY(Transient)
    TWeakObjectPtr<UCIInventoryComponent> BoundInventory;
    UPROPERTY(Transient)
    TObjectPtr<UCIInventoryPromptWidget> InventoryPrompt;
    UPROPERTY(Transient)
    TMap<EItemType, TObjectPtr<UTexture2D>> ItemIcons;

    // 목표 열쇠 수는 팀에서 정한 값으로 바꿀 수 있게 HUD 설정으로 둠
    UPROPERTY(EditDefaultsOnly, Category = "HUD|Inventory", meta = (ClampMin = "1"))
    int32 RequiredKeyCount = 3;
    double InventoryNoticeUntil = 0.0;

    // 수색/은신 안내를 먼저 확인하고, 대상이 없으면 벽 넘기 안내 확인함
    void UpdateVaultPrompt();
    // 팀원 컴포넌트와 같은 거리와 채널로 수색/은신 대상을 찾음
    bool UpdateFurniturePrompt();
    // 서버가 승인한 탈출 유지 중에는 일반 상호작용 안내보다 먼저 표시함
    bool UpdateEscapeHoldPrompt();
    bool ShowEscapePrompt(float Duration, bool bHolding, float Remaining);
    void ShowContextPrompt(const FText& Key, const FText& Action);

    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> VaultPrompt;

    // 수색/은신/벽 넘기에서 같은 상호작용 위젯을 재사용함
    UPROPERTY(Transient)
    TSubclassOf<UUserWidget> VaultPromptClass;

    void OpenMatchMenu();
    bool ShowMatchOverlay();

    UPROPERTY(Transient)
    TObjectPtr<UCIMatchMenuWidget> MatchMenu;

    UPROPERTY(Transient)
    TObjectPtr<UInputComponent> MenuInput;

    bool bOpeningPresentation = false; // 컷신 중 HUD 갱신과 ESC 메뉴 열기를 건너뜀
    bool bResultShown = false;
    bool bPreviousCursor = false;
    // 경기 화면에 띄울 위젯 클래스
    UPROPERTY(EditDefaultsOnly, Category = "HUD")
    TSubclassOf<UUserWidget> HUDWidgetClass;

    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> HUDWidget;

    // 경찰/도둑 HUD를 바꿔주는 스위처
    UPROPERTY(Transient)
    TObjectPtr<UWidgetSwitcher> RoleSwitcher;

    // 남은 시간 표시 (분:초)
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RemainingTimeText;

    // 같은 초를 다시 표시하지 않게 마지막 표시값 저장
    int32 LastDisplayedSeconds = INDEX_NONE;
    // 위젯 생성 시도했는지 기록
    bool bTriedCreateWidget = false;
};
