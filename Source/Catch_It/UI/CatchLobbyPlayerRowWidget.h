// CatchLobbyPlayerRowWidget.h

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
	// 플레이어 정보를 설정하는 함수.
    void SetPlayerInfo(APlayerState* State, bool bSelf);

protected:
	// 위젯이 재구성될 때 호출되는 함수.
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UPROPERTY(Transient) TObjectPtr<UBorder> Background;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> NameText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SelfText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> RoleText;
};
