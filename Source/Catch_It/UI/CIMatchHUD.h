#pragma once

#include "GameFramework/HUD.h"
#include "CIMatchHUD.generated.h"

class UUserWidget;
class UCIMatchMenuWidget;
class UInputComponent;
class UTextBlock;
class UWidgetSwitcher;

// 내 역할이랑 경기 남은 시간을 보여주는 HUD
UCLASS()
class CATCH_IT_API ACIMatchHUD : public AHUD
{
    GENERATED_BODY()

public:
    ACIMatchHUD();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void CloseMatchMenu();

private:
    // 내 입력 설정과 앞쪽 창문을 확인해서 벽 넘기 안내만 갱신함
    void UpdateVaultPrompt();

    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> VaultPrompt;

    // 기존 상호작용 위젯을 재사용함. 수색 안내와는 별도 인스턴스임
    UPROPERTY(Transient)
    TSubclassOf<UUserWidget> VaultPromptClass;

    void OpenMatchMenu();
    bool ShowMatchOverlay();

    UPROPERTY(Transient)
    TObjectPtr<UCIMatchMenuWidget> MatchMenu;

    UPROPERTY(Transient)
    TObjectPtr<UInputComponent> MenuInput;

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
