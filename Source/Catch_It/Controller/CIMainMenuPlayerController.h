// CIMainMenuPlayerController.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CIMainMenuPlayerController.generated.h"

class UCatchMainMenuWidget;

// 메뉴 전용 레벨에서 사용하는 PlayerController.
// 메인메뉴 위젯에서 입력받은 IP주소를 통해 서버에 접속한다.

UCLASS()
class CATCH_IT_API ACIMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	// 게임 시작 시, 화면에 MainMenu Widget을 표시하기 위한 BeginPlay() 함수.
	virtual void BeginPlay() override;

	// 입력받은 IP주소(ServerAddress)를 통해 해당 IP의 서버에 접속하는 함수.
	UFUNCTION()
	void JoinServer(const FString& ServerAddress);

private:
	// 접속 시도할 서버의 IP주소를 입력받는 MainMenu Widget의 클래스.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = ASUIPlayerController, Meta = (AllowPrivateAccess))
	TSubclassOf<UCatchMainMenuWidget> MainMenuUIClass;
};
