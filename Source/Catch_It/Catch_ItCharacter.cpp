// Copyright Epic Games, Inc. All Rights Reserved.

#include "Catch_ItCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"


ACatch_ItCharacter::ACatch_ItCharacter()
{

	// 플레이어 충돌 확인용 캡슐크기 설정하는 코드
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	// Controller 회전에 따라 캐릭터가 자동으로 회전하지 않도록 설정함
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// 나중에 마우스 방향으로 캐릭터 회전 구현할 때는 false로 변경해야함 (반드시 기억해야한다!)
	GetCharacterMovement()->bOrientRotationToMovement = false;


	//이동 방향으로 회전할 때의 회전 속도.
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 640.0f, 0.0f);

	//캐릭터가 바닥? 기준으로 이동하도록 제한함
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;
	
	//Spring Arm 생성
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);


	// 카메라 방향을 일정하게 유지하기 위해 캐릭터가 회전하더라도 카메라까지 같이 회전하지 않게 한다. (매우 중요함)
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->TargetArmLength = 800.0f;

	// 카메라 각도 설정입니다.
	CameraBoom->SetRelativeRotation(
		FRotator(-60.0f, 0.0f, 0.0f)
	);

	// 그럴일은 없겠지만 장애물,벽에 부딪혀 카메라 거리가 자동으로 줄어드는 기능을 사용하지 않도록 한다.
	CameraBoom->bDoCollisionTest = false;


	TopDownCameraComponent =
		CreateDefaultSubobject<UCameraComponent>(
			TEXT("TopDownCamera")
		);

	// Spring Arm 끝부분에 카메라 부착함
	TopDownCameraComponent->SetupAttachment(
		CameraBoom,
		USpringArmComponent::SocketName
	);

	// Controller 회전에 따라 카메라가 회전하지 않도록 한다.	
	TopDownCameraComponent->bUsePawnControlRotation = false;

	//매 프레임 마우스 위치를 확인하여 캐릭터 회전을 처리할 때 사용할 예정임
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
		//다른 플레이어 캐릭터는 내 마우스 커서를 기준으로 회전하면(ㅈ되겠죠)안 되기 때문에 IsLocallyControlled()를 확인합시다~
		if (IsLocallyControlled())
		{
			RotateToMouseCursor();
		}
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
		 // IA_Move가 입력되는 동안 Move() 함수를 실행하고요
		 // W / A / S / D를 누르고 있는 동안
		 // ETriggerEvent::Triggered가 지속적으로 발생하는지 확인해야함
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
	// IA_Move에서 2D 이동 입력값을 가져옴
	const FVector2D MovementVector = Value.Get<FVector2D>();

	if (!TopDownCameraComponent)
	{
		return;
	}

	//카메라의 현재 회전값을 가져온다.
	const FRotator CameraRotation =
		TopDownCameraComponent->GetComponentRotation();
	const FRotator CameraYawRotation(
		0.0f,
		CameraRotation.Yaw,
		0.0f
	);

	// 카메라의 Yaw를 기준으로 화면 위/아래 방향에 해당하는 Forward 방향을 계산한다.
	const FVector ForwardDirection =
		FRotationMatrix(CameraYawRotation).GetUnitAxis(EAxis::X);

	// 카메라의 Yaw를 기준으로 화면 왼쪽/오른쪽에 해당하는 Right 방향을 계산한다.
	const FVector RightDirection =
		FRotationMatrix(CameraYawRotation).GetUnitAxis(EAxis::Y);

	if (!FMath::IsNearlyZero(MovementVector.Y))
	{
		// W를 누르면 카메라 기준 화면 위쪽으로 이동하고, S를 누르면 그 반대 방향으로 이동한다.
		AddMovementInput(
			ForwardDirection,
			MovementVector.Y
		);
	}
	if (!FMath::IsNearlyZero(MovementVector.X))
	{
		// D를 누르면 카메라 기준 오른쪽, A를 누르면 카메라 기준 왼쪽으로 이동한다.
		AddMovementInput(
			RightDirection,
			MovementVector.X
		);
	}
}

void ACatch_ItCharacter::RotateToMouseCursor()
{
	// 마우스 커서 위치는 PlayerController가 가지고 있기 때문에 Character에서 PlayerController에 접근해야 한다.
	APlayerController* PlayerController =
		Cast<APlayerController>(GetController());

	// PlayerController를 가져오지 못한 경우 회전 처리 중단
	if (!PlayerController)
	{
		return;
	}
	FHitResult HitResult;

	// 현재 마우스 커서 위치에서 월드 방향으로 Visibility Trace를 실행한다.
	const bool bHit =
		PlayerController->GetHitResultUnderCursor(
			ECC_Visibility,
			false,
			HitResult
		);

	// 마우스 아래에서 충돌 지점을 찾지 못하면 회전하지 않는다.
	if (!bHit)
	{
		return;
	}

	// 캐릭터 위치에서 마우스 위치까지의 방향을 구한다.
	FVector MouseDirection =
		HitResult.ImpactPoint - GetActorLocation();

	MouseDirection.Z = 0.0f;

	// 캐릭터와 마우스 위치가 거의 같은 경우 방향을 계산할 수 없으므로 회전을 생략한다. (그러니까 캐릭터하고 마우스 곂쳐있으면 당연히 회전이 안 되겠죠~?)
	if (MouseDirection.IsNearlyZero())
	{
		return;
	}

	// 방향 벡터를 회전값으로 변환한다.
	const FRotator TargetRotation =
		MouseDirection.Rotation();

	// Pitch / Roll은 사용하지 않고 Yaw 값만 사용하여 캐릭터를 좌우 회전시킨다.
	SetActorRotation(
		FRotator(
			0.0f,
			TargetRotation.Yaw,
			0.0f
		)
	);
}