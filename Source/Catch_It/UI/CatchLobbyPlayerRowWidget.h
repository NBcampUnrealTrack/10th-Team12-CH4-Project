#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CatchLobbyPlayerRowWidget.generated.h"
class APlayerState;
class UBorder;
class UTextBlock;

UCLASS(Blueprintable)
class CATCH_IT_API UCatchLobbyPlayerRowWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetPlayerInfo(APlayerState* State, bool bSelf);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<UBorder> Background;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> NameText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SelfText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> RoleText;
};
