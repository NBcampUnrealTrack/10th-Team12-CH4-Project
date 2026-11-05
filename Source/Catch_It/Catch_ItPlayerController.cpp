// Copyright Epic Games, Inc. All Rights Reserved.

#include "Catch_ItPlayerController.h"
#include "Engine/World.h"
#include "GameMode/CIGameModeBase.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"


ACatch_ItPlayerController::ACatch_ItPlayerController()
{
	// 마우스 커서를 항상 표시한다.
	bShowMouseCursor = true;

	DefaultMouseCursor = EMouseCursor::Default;
}

void ACatch_ItPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	// 메인 메뉴에서 UI Only로 설정되어 있던 입력 모드를 게임 플레이용 Game Only 모드로 되돌린다.
	FInputModeGameOnly GameInputMode;

	SetInputMode(GameInputMode);

	// 마우스 커서 위치를 이용해 캐릭터가 바라보는 방향을 계산하기 때문에 Game Only 상태에서도 마우스 커서는 계속 표시한다.
	SetShowMouseCursor(true);

	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
}

void ACatch_ItPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	/**
	 * Enhanced Input Mapping Context는
	 * 실제 키보드/마우스를 가지고 있는 로컬 플레이어에게만 등록한다.
	 *
	 * 멀티플레이 환경에서 다른 플레이어의 Controller에
	 * 내 키보드 입력이 등록되는 것을 방지한다.
	 */
	if (!IsLocalPlayerController())
	{
		return;
	}


	/**
	 * 현재 LocalPlayer에서
	 * Enhanced Input Subsystem을 가져온다.
	 */
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(
			GetLocalPlayer()
		);


	if (InputSubsystem && DefaultMappingContext)
	{
		/**
		 * 기본 Mapping Context 등록.
		 */
		InputSubsystem->AddMappingContext(
			DefaultMappingContext,
			0
		);
	}
}
void ACatch_ItPlayerController::ServerForfeitMatch_Implementation()
{
	if (ACIGameModeBase* Mode = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		Mode->ReportForfeit(this);
	}
}
