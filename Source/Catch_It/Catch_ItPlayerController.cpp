// Copyright Epic Games, Inc. All Rights Reserved.

#include "Catch_ItPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"


ACatch_ItPlayerController::ACatch_ItPlayerController()
{
	/**
	 * 마우스 커서를 항상 표시한다.
	 */
	bShowMouseCursor = true;

	DefaultMouseCursor = EMouseCursor::Default;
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