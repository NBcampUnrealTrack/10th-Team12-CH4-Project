#pragma once

#include "GameFramework/HUD.h"
#include "CIMatchHUD.generated.h"

class UUserWidget;
class UTextBlock;
class UWidgetSwitcher;

UCLASS()
class CATCH_IT_API ACIMatchHUD : public AHUD
{
    GENERATED_BODY()

public:
    ACIMatchHUD();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(EditDefaultsOnly, Category = "HUD")
    TSubclassOf<UUserWidget> HUDWidgetClass;

    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> HUDWidget;

    UPROPERTY(Transient)
    TObjectPtr<UWidgetSwitcher> RoleSwitcher;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RemainingTimeText;

    int32 LastDisplayedSeconds = INDEX_NONE;
    bool bTriedCreateWidget = false;
};
