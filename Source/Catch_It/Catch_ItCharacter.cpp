// Copyright Epic Games, Inc. All Rights Reserved.

#include "Catch_ItCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"


ACatch_ItCharacter::ACatch_ItCharacter()
{
	/**
	 * 플레이어 충돌 확인용 캡슐서정
	 */
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;

	/**
	 * 이동 방향으로 회전할 때의 회전 속도.
	 */
	GetCharacterMovement()->RotationRate =
		FRotator(0.0f, 640.0f, 0.0f);


	/**
	 * Top Down 게임이므로 캐릭터 이동을
	 * 지면에 고정? 제한시킴
	 */
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;


	/**
	 * 캐릭터 위쪽에 카메라를 배치하기 위한 Spring Arm 생성하고
	 */
	CameraBoom =
		CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));

	CameraBoom->SetupAttachment(RootComponent);

	/**
	 * 캐릭터가 회전하더라도 카메라까지 같이 회전하지 않게 한다. (매우 중요함)
	 *
	 * 탑뷰 카메라 방향을 일정하게 유지하기 위한 설정입니다.
	 */
	CameraBoom->SetUsingAbsoluteRotation(true);

	CameraBoom->TargetArmLength = 800.0f;

	/**
	 * 캐릭터를 위에서 비스듬히 내려다보는 각도. 인데 
	 * 이건 나중에 완전 수직으로 바라복게 변경해야함
	 */
	CameraBoom->SetRelativeRotation(
		FRotator(-60.0f, 0.0f, 0.0f)
	);

	/**
	 * 벽이나 오브젝트에 Spring Arm이 부딪혀
	 * 카메라 거리가 자동으로 줄어드는 기능을 사용하지 않도록 한다.
	 */
	CameraBoom->bDoCollisionTest = false;


	TopDownCameraComponent =
		CreateDefaultSubobject<UCameraComponent>(
			TEXT("TopDownCamera")
		);

	TopDownCameraComponent->SetupAttachment(
		CameraBoom,
		USpringArmComponent::SocketName
	);

	/**
	 * Controller 회전에 따라 카메라가 회전하지 않도록 한다.
	 */
	TopDownCameraComponent->bUsePawnControlRotation = false;


	/**
	 * 매 프레임 마우스 위치를 확인하여
	 * 캐릭터 회전을 처리할 때 사용할 예정임
	 */
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}


void ACatch_ItCharacter::BeginPlay()
{
	Super::BeginPlay();
}


void ACatch_ItCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}


void ACatch_ItCharacter::SetupPlayerInputComponent(
	UInputComponent* PlayerInputComponent
)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent =
		Cast<UEnhancedInputComponent>(PlayerInputComponent);

	if (EnhancedInputComponent)
	{
		/**
		 * IA_Move가 입력되는 동안 Move() 함수를 실행학고요
		 * W / A / S / D를 누르고 있는 동안
		 * ETriggerEvent::Triggered가 지속적으로 발생하는지 확인해야함
		 */
		if (MoveAction)
		{
			EnhancedInputComponent->BindAction(
				MoveAction,
				ETriggerEvent::Triggered,
				this,
				&ACatch_ItCharacter::Move
			);
		}
	}
}

void ACatch_ItCharacter::Move(const FInputActionValue& Value)
{
	/**
	 * IA_Move는 Axis2D이니까
	 * 입력값을 FVector2D로 받아와야하고
	 */
	const FVector2D MovementVector =
		Value.Get<FVector2D>();


	/**
	 * W / S 입력.
	 * World X축을 기준으로 캐릭터를 이동시킨다.
	 */
	if (!FMath::IsNearlyZero(MovementVector.Y))
	{
		AddMovementInput(
			FVector::ForwardVector,
			MovementVector.Y
		);
	}


	/**
	 * A / D 입력.
	 * World Y축을 기준으로 캐릭터를 이동시킨다.
	 */
	if (!FMath::IsNearlyZero(MovementVector.X))
	{
		AddMovementInput(
			FVector::RightVector,
			MovementVector.X
		);
	}
}