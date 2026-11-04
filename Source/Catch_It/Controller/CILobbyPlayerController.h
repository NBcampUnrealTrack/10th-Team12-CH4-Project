// CILobbyPlayerController.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CILobbyPlayerController.generated.h"

class UCatchLobbyWidget;

// 역할 선택에는 기존의 CIPlayerState RPC를 사용.
UCLASS()
class CATCH_IT_API ACILobbyPlayerController : public APlayerController
{
    GENERATED_BODY()

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
    // 로비 화면 UI 클래스.
    // Blueprint에서 WBP_Lobby를 기본 값으로 지정.
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    TSubclassOf<UCatchLobbyWidget> LobbyWidgetClass;

private:
    // 로비 화면 UI 인스턴스.
    UPROPERTY(Transient)
    TObjectPtr<UCatchLobbyWidget> LobbyWidgetInstance;
};
