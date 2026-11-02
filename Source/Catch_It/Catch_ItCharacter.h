// Copyright Epic Games, Inc. All Rights Reserved.
// 혼잣말이 조금 많을 수도 있음
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Catch_ItCharacter.generated.h"


// 필요한 타입만 미리 선언하고
class UCameraComponent;
class USpringArmComponent;
class UInputAction;

struct FInputActionValue;

/**
 * 현재 담당 기능입니다~~ 0o0
 * - Top Down 카메라
 * - WASD 이동
 *
 * 추후 추가 예정해야 하는데 아~ 졸라게 어려워질지도~
 * - 마우스 커서 방향 바라보기
 * - 캐릭터 역할(경찰 / 도둑)
 * - 상호작용
 */
UCLASS(abstract)
class ACatch_ItCharacter : public ACharacter
{
	GENERATED_BODY()

private:

	/**
	 * 탑 다운 카메라 제작하기
	 */
	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = "Components",
		meta = (AllowPrivateAccess = "true")
	)
	UCameraComponent* TopDownCameraComponent;

	/**
	 * 캐릭터와 카메라 사이의 거리 유지하기
	 */
	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = "Components",
		meta = (AllowPrivateAccess = "true")
	)
	USpringArmComponent* CameraBoom;


protected:

	/**
	 * WASD 이동에 사용되는 Enhanced Input Action.
	 *
	 * Blueprint의 Character에서 IA_Move를 지정해야 한다. (이거 설정 안 하고 왜 안 됨? 이라는 말은 ㄴㄴ 요)
	 * Value Type은 Axis2D를 사용해야하고
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* MoveAction;


public:

	ACatch_ItCharacter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Character가 입력을 받을 때 인풋액션에 연결
	 */
	virtual void SetupPlayerInputComponent(
		class UInputComponent* PlayerInputComponent
	) override;


protected:
	// IA_Move 입력을 받아 WASD 이동을 처리하시고요
	void Move(const FInputActionValue& Value);
	// 마우스 커서가 가리키는 월드 위치를 기준으로 캐릭터가 바라보는 방향을 계산하고 회전시킨다.
	void RotateToMouseCursor();


public:

	FORCEINLINE UCameraComponent* GetTopDownCameraComponent() const
	{
		return TopDownCameraComponent;
	}

	FORCEINLINE USpringArmComponent* GetCameraBoom() const
	{
		return CameraBoom;
	}
};