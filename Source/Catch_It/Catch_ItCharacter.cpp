// Copyright Epic Games, Inc. All Rights Reserved.
//아ㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏㅏ

#include "Catch_ItCharacter.h"
#include "EngineUtils.h"
#include "UI/CIVaultWindow.h"
#include "Interaction/CIEscapeDoor.h"

#include "Interaction/CIInteractionComponent.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "DrawDebugHelpers.h"

#include "Movement/CICharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Interaction/CIInventoryComponent.h"

#include "GameFramework/RootMotionSource.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"

#include "Math/RotationMatrix.h"
#include "Net/UnrealNetwork.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "State/CIPlayerState.h"
#include "State/CIGameStateBase.h"

// 창문 넘기 Root Motion Source 식별 이름
static const FName CIVaultMotionName(TEXT("CI_Vault"));

// 생성자
ACatch_ItCharacter::ACatch_ItCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCICharacterMovementComponent>(
		ACharacter::CharacterMovementComponentName
	)
	)
{
	// 플레이어 충돌 확인용 캡슐크기 설정하는 코드
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	// Controller 회전에 따라 캐릭터가 자동으로 회전하지 않도록 설정함
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// 나중에 마우스 방향으로 캐릭터 회전 구현할 때는 false로 변경해야함 (반드시 기억해야한다!)
	GetCharacterMovement()->bOrientRotationToMovement = false;

	// Controller 회전 방향을 자동으로 사용하지 않는다.
	GetCharacterMovement()->bUseControllerDesiredRotation = false;

	//이동 방향으로 회전할 때의 회전 속도.
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 640.0f, 0.0f);

	//캐릭터가 바닥? 기준으로 이동하도록 제한함
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;

	// Dedicated Server에서 캐릭터 상태가 다른 Client에게 복제되도록 설정
	bReplicates = true;
	SetReplicateMovement(true);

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
	// 에셋 참조를 기본값으로 보관하여 패키징 시에도 시야 머티리얼이 포함되도록 한다.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> VisionMaterial(
		TEXT("/Game/YunHongIn/Materials/M_PlayerVisionMask.M_PlayerVisionMask"));

	if (VisionMaterial.Succeeded())
	{
		VisionMaskMaterial = VisionMaterial.Object;
	}
}



void ACatch_ItCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 체력 시스템 초기화
	// 현재 체력은 서버에서 관리한다.
	if (HasAuthority())
	{
		// 최대 체력은 최소 1 이상으로 설정한다.
		MaxHealth = FMath::Max(1, MaxHealth);

		// 게임 시작 시 체력을 최대치로 설정한다.
		CurrentHealth = MaxHealth;

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Health] Initialized - %s : %d / %d"),
			*GetName(),
			CurrentHealth,
			MaxHealth
		);
	}

	// 게임 시작 시 현재 캐릭터의 방향을 마지막으로 서버에 전송한 방향으로 저장한다.
	LastSentFacingYaw = GetActorRotation().Yaw;

	// 공격할 때 사용할 마지막 유효 마우스 목표 방향을 초기화한다.
	LastValidMouseAimYaw = LastSentFacingYaw;

	//현재 캐릭터의 초기 방향을 Replication 변수에도 저장한다.
	if (HasAuthority())
	{
		ReplicatedFacingYaw = GetActorRotation().Yaw;
	}
	InitializePlayerRole();

	if (Cast<UCICharacterMovementComponent>(
		GetCharacterMovement()))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Movement] CICharacterMovementComponent Active")
		);
	}
	else
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[Movement] Custom Movement Component Missing")
		);
	}
}


void ACatch_ItCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// PlayerController에 Possess된 이후 역할 정보를 연결한다.
	InitializePlayerRole();
}


void ACatch_ItCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	//이 시점에 경찰 / 도둑 역할 정보를 가져온다.
	InitializePlayerRole();
}


void ACatch_ItCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 창문 넘기 진행 상태 확인
	UpdateVaultMovement();

	if (IsLocallyControlled())
	{
		UpdateMouseFacing(DeltaSeconds);
	}

	UpdateVisionMask();
}


void ACatch_ItCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 게임이 종료될 때, 시야 마스크를 해제해서 메모리 누수를 방지.
	RemoveVisionMask();

	Super::EndPlay(EndPlayReason);
}

void ACatch_ItCharacter::UpdateVisionMask()
{
	const APlayerController* LocalController = Cast<APlayerController>(GetController());
	// 전용 서버와 다른 플레이어의 캐릭터에는 화면 효과를 적용하지 않는다.
	if (GetNetMode() == NM_DedicatedServer || !LocalController || !LocalController->IsLocalController())
	{
		RemoveVisionMask();
		return;
	}
	// 서버에서 복제된 진행 상태를 기준으로 본 게임(Chasing)에서만 시야를 제한.
	// 준비 시간이나 게임 종료 상태로 바뀌면 기존 마스크도 해제.
	const ACIGameStateBase* MatchState = GetWorld()->GetGameState<ACIGameStateBase>();
	if (!IsValid(MatchState) || MatchState->Phase != ECIMatchPhase::Chasing)
	{
		RemoveVisionMask();
		return;
	}

	// 카메라가 없거나 시야 마스크가 없을 경우에도 함수를 탈출.
	if (!TopDownCameraComponent || !VisionMaskMaterial)
	{
		return;
	}

	// BeginPlay 이후에 소유권이 도착하는 클라이언트도 최초로 조종할 때 생성.
	if (!VisionMaskInstance)
	{
		VisionMaskInstance = UMaterialInstanceDynamic::Create(VisionMaskMaterial, this);
		if (!VisionMaskInstance)
		{
			return;
		}
		TopDownCameraComponent->AddOrUpdateBlendable(VisionMaskInstance, 1.0f);
	}

	// 마우스 방향 회전이 끝난 뒤 위치와 방향, 전방과 주변 장애물까지의 거리를 갱신.
	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	// 플레이어를 중심으로 원형 시야를 구현할 좌표.
	VisionMaskInstance->SetVectorParameterValue(TEXT("VisionOrigin"), FLinearColor(Origin.X, Origin.Y, Origin.Z, 0.0f));
	// 플레이어 전방 시야를 구현할 ForwardVector.
	VisionMaskInstance->SetVectorParameterValue(TEXT("VisionForward"), FLinearColor(Forward.X, Forward.Y, 0.0f, 0.0f));
	// 플레이어 중심의 원형 시야 범위.
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionNearRadius"), FMath::Max(0.0f, VisionNearRadius));
	// 플레이어 전방 시야 범위.
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionForwardDistance"), FMath::Max(0.0f, VisionForwardDistance));
	// 원형과 부채꼴 경계의 그라데이션 폭을 전달.
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionEdgeSoftness"), FMath::Max(0.0f, VisionEdgeSoftness));

	UpdateVisionOcclusion(Origin, Forward);
}

void ACatch_ItCharacter::UpdateVisionOcclusion(const FVector& Origin, const FVector& Forward)
{
	const int32 SampleCount = FMath::Clamp(VisionTraceSamples, 33, 721);
	// 플레이어 전방 시야 거리.
	const float TraceRange = FMath::Max(1.0f, VisionForwardDistance);
	// 플레이어 주변 시야 거리.
	const float CircleRange = FMath::Max(1.0f, VisionNearRadius);
	// 첫 번째 행은 전방 90도, 두 번째 행은 주변 360도의 충돌 거리와 표면 방향.
	VisionTraceData.SetNumUninitialized(SampleCount * 2);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerVision), true, this);
	// 다른 플레이어의 캡슐, 메시, 부착물 때문에 시야가 잘리지 않도록 제외.
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		// 플레이어 캐릭터는 무시하도록 설정.
		Params.AddIgnoredActor(*It);
		TArray<AActor*> AttachedActors;
		It->GetAttachedActors(AttachedActors, true, true);
		Params.AddIgnoredActors(AttachedActors);
	}

	const FVector TraceStart = Origin + FVector(0.0f, 0.0f, VisionTraceHeightOffset);
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionTraceHeight"), TraceStart.Z);
	const FVector Side(-Forward.Y, Forward.X, 0.0f);
	for (int32 Index = 0; Index < SampleCount; ++Index)
	{
		// 플레이어 시야 각도.
		const float Angle = FMath::DegreesToRadians(-45.0f + 90.0f * Index / (SampleCount - 1));
		// 플레이어 시야 거리.
		const FVector RayDirection = Forward * FMath::Cos(Angle) + Side * FMath::Sin(Angle);

		FHitResult Hit;
		// LineTrace를 쏴서 시야 범위 안에 물체 충돌 여부를 저장.
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(
			Hit, TraceStart, TraceStart + RayDirection * TraceRange, VisionTraceChannel, Params);

		// 충돌했으면 첫 장애물까지, 아니면 최대 거리까지 시야 마스크 설정.
		// 표면을 복원할 수 있도록 실제 충돌 거리와 충돌면의 법선을 함께 전달.
		const float VisibleDistance = bBlocked ? FMath::Max(0.0f, Hit.Distance) : TraceRange;

		const FVector Normal = bBlocked ? Hit.ImpactNormal.GetSafeNormal() : FVector::ZeroVector;
		// R은 정규화된 거리, GBA는 -1~1 법선을 0~1로 변환한 값. 무충돌은 (0.5, 0.5, 0.5).
		VisionTraceData[Index] = FLinearColor(FMath::Clamp(VisibleDistance / TraceRange, 0.0f, 1.0f),
			Normal.X * 0.5f + 0.5f, Normal.Y * 0.5f + 0.5f, Normal.Z * 0.5f + 0.5f);
		// 주변 시야는 바라보는 방향과 무관하게 월드 XY 평면 전체를 검사.
		// 마지막 방향 다음에는 첫 방향으로 이어지므로 360도 끝점을 중복하지 않는다.
		const float CircleAngle = 2.0f * PI * Index / SampleCount;
		const FVector CircleDirection(FMath::Cos(CircleAngle), FMath::Sin(CircleAngle), 0.0f);

		FHitResult CircleHit;
		const bool bCircleBlocked = GetWorld()->LineTraceSingleByChannel(
			CircleHit, TraceStart, TraceStart + CircleDirection * CircleRange, VisionTraceChannel, Params);
		const float CircleDistance = bCircleBlocked ? FMath::Max(0.0f, CircleHit.Distance) : CircleRange;
		const FVector CircleNormal = bCircleBlocked ? CircleHit.ImpactNormal.GetSafeNormal() : FVector::ZeroVector;
		VisionTraceData[SampleCount + Index] = FLinearColor(FMath::Clamp(CircleDistance / CircleRange, 0.0f, 1.0f),
			CircleNormal.X * 0.5f + 0.5f, CircleNormal.Y * 0.5f + 0.5f, CircleNormal.Z * 0.5f + 0.5f);
	}

	if (!VisionTraceTarget || VisionTraceTarget->SizeX != SampleCount || VisionTraceTarget->SizeY != 2)
	{
		if (VisionTraceTarget)
		{
			VisionTraceTarget->OnCanvasRenderTargetUpdate.RemoveDynamic(this, &ThisClass::DrawVisionTraceDistances);
		}
		VisionTraceTarget = UCanvasRenderTarget2D::CreateCanvasRenderTarget2D(
			this, UCanvasRenderTarget2D::StaticClass(), SampleCount, 2);
		if (!VisionTraceTarget)
		{
			return;
		}
		// 거리와 법선 데이터이므로 색상 감마 보정, 보간, 밉맵을 사용하지 않는다.
		VisionTraceTarget->RenderTargetFormat = RTF_RGBA16f;
		VisionTraceTarget->bForceLinearGamma = true;
		VisionTraceTarget->TargetGamma = 1.0f;
		VisionTraceTarget->Filter = TF_Nearest;
		VisionTraceTarget->bAutoGenerateMips = false;
		VisionTraceTarget->ClearColor = FLinearColor::Black;
		VisionTraceTarget->OnCanvasRenderTargetUpdate.AddDynamic(this, &ThisClass::DrawVisionTraceDistances);
		VisionTraceTarget->UpdateResource();
		VisionMaskInstance->SetTextureParameterValue(TEXT("VisionTraceDistances"), VisionTraceTarget);
	}
	else
	{
		// 매 프레임 새 텍스처를 할당하지 않고 기존 리소스에 거리만 다시 기록한다.
		VisionTraceTarget->FastUpdateResource();
	}
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionTraceSampleCount"), SampleCount);
}

void ACatch_ItCharacter::DrawVisionTraceDistances(UCanvas* Canvas, int32 Width, int32 Height)
{
	if (!Canvas || VisionTraceData.Num() != Width * Height)
	{
		return;
	}
	for (int32 Index = 0; Index < VisionTraceData.Num(); ++Index)
	{
		const FLinearColor& TraceData = VisionTraceData[Index];
		Canvas->K2_DrawTexture(nullptr, FVector2D(Index % Width, Index / Width), FVector2D(1.0f, 1.0f),
			FVector2D::ZeroVector, FVector2D::UnitVector, TraceData, BLEND_Opaque);
	}
}

void ACatch_ItCharacter::RemoveVisionMask()
{
	// Chasing 종료나 소유권 해제 시 전방과 주변 검사에 사용한 임시 리소스도 정리.
	if (VisionTraceTarget)
	{
		VisionTraceTarget->OnCanvasRenderTargetUpdate.RemoveDynamic(this, &ThisClass::DrawVisionTraceDistances);
		VisionTraceTarget = nullptr;
		VisionTraceData.Reset();
	}
	if (VisionMaskInstance)
	{
		if (TopDownCameraComponent)
		{
			TopDownCameraComponent->RemoveBlendable(VisionMaskInstance);
		}
		VisionMaskInstance = nullptr;
	}
}


void ACatch_ItCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent =
		Cast<UEnhancedInputComponent>(PlayerInputComponent);

	if (!EnhancedInputComponent)
	{
		return;
	}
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
	if (AttackAction)
	{
		EnhancedInputComponent->BindAction(
			AttackAction,
			ETriggerEvent::Started,
			this,
			&ACatch_ItCharacter::OnAttack
		);
	}
	// Space Bar를 누르면 창문 넘기 입력 처리
	if (VaultAction)
	{
		EnhancedInputComponent->BindAction(
			VaultAction,
			ETriggerEvent::Started,
			this,
			&ACatch_ItCharacter::OnVault
		);
	}
	// Left Ctrl을 누르면 아이템 사용 입력 처리
	if (UseItemAction)
	{
		EnhancedInputComponent->BindAction(
			UseItemAction,
			ETriggerEvent::Started,
			this,
			&ACatch_ItCharacter::OnUseItem
		);
	}
	// F키를 누르면 상호작용 입력 처리
	if (InteractAction)
	{
		EnhancedInputComponent->BindAction(
			InteractAction,
			ETriggerEvent::Started,
			this,
			&ACatch_ItCharacter::OnInteract
		);
	}
	// F키를 놓았을 때 탈출구 상호작용을 취소한다.
	EnhancedInputComponent->BindAction(
		InteractAction,
		ETriggerEvent::Completed,
		this,
		&ACatch_ItCharacter::OnInteractReleased
	);

	// 입력이 취소된 경우에도 탈출 진행을 취소한다.
	EnhancedInputComponent->BindAction(
		InteractAction,
		ETriggerEvent::Canceled,
		this,
		&ACatch_ItCharacter::OnInteractReleased
	);
}


void ACatch_ItCharacter::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);


	// 서버가 가지고 있는 캐릭터의 바라보는 방향을 다른 Client들에게 Replication한다.
	DOREPLIFETIME_CONDITION(
		ACatch_ItCharacter,
		ReplicatedFacingYaw,
		COND_SkipOwner
	);
	DOREPLIFETIME(ACatch_ItCharacter, CurrentHealth);
}

void ACatch_ItCharacter::OnInteractReleased()
{
	// 자신이 조종하는 캐릭터에서만 입력 처리
	if (!IsLocallyControlled())
	{
		return;
	}

	// 기존 상호작용 컴포넌트에 키 해제를 전달한다.
	if (UCIInteractionComponent* Interaction =
		FindComponentByClass<UCIInteractionComponent>())
	{
		Interaction->StopInteract();
	}
}




void ACatch_ItCharacter::Move(const FInputActionValue& Value)
{
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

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


void ACatch_ItCharacter::UpdateMouseFacing(float DeltaSeconds)
{
	APlayerController* PlayerController =
		Cast<APlayerController>(GetController());

	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	if (!PlayerController)
	{
		return;
	}

	// 마우스 방향에 빠르게 반응하면서 자연스러운 회전 유지
	constexpr float TurnSpeed = 1800.0f;

	// 캐릭터 중심과 마우스 사이의 최소 월드 거리 (cm)
	constexpr float MinAimDistance = 3.0f;



	FVector MouseWorldLocation;
	FVector MouseWorldDirection;

	const bool bDeprojectSuccess =
		PlayerController->DeprojectMousePositionToWorld(
			MouseWorldLocation,
			MouseWorldDirection
		);

	if (!bDeprojectSuccess)
	{
		return;
	}

	if (FMath::IsNearlyZero(MouseWorldDirection.Z))
	{
		return;
	}

	const float CharacterZ = GetActorLocation().Z;

	const float Distance =
		(CharacterZ - MouseWorldLocation.Z)
		/ MouseWorldDirection.Z;

	if (Distance < 0.0f)
	{
		return;
	}

	const FVector MouseWorldPoint =
		MouseWorldLocation
		+ MouseWorldDirection * Distance;

	FVector FacingDirection =
		MouseWorldPoint - GetActorLocation();

	FacingDirection.Z = 0.0f;

	// 회전을 중단하여 불안정한 방향 전환을 방지한다.
	if (FacingDirection.SizeSquared() <
		FMath::Square(MinAimDistance))
	{
		return;
	}

	// 마우스가 위치한 방향
	const float TargetYaw =
		FacingDirection.Rotation().Yaw;

	// 공격은 몸 회전 속도와 무관하게 이 목표 방향을 사용한다.
	LastValidMouseAimYaw = TargetYaw;

	// 현재 캐릭터가 바라보는 방향
	const float CurrentYaw =
		GetActorRotation().Yaw;

	const float DeltaYaw =
		FMath::FindDeltaAngleDegrees(
			CurrentYaw,
			TargetYaw
		);

	// 이번 프레임에서 회전 가능한 최대 각도
	const float MaxRotationStep =
		TurnSpeed * FMath::Max(DeltaSeconds, 0.0f);

	// 목표 각도까지 한 번에 회전하지 않도록 제한
	const float RotationStep =
		FMath::Clamp(
			DeltaYaw,
			-MaxRotationStep,
			MaxRotationStep
		);

	// 현재 각도에서 조금씩 목표 각도로 이동
	const float SmoothedYaw =
		FRotator::NormalizeAxis(
			CurrentYaw + RotationStep
		);

	// 실제 캐릭터 회전 적용
	ApplyFacingYaw(SmoothedYaw);

	// 기존 회전 동기화 방식 유지
	FacingSyncElapsedTime += DeltaSeconds;

	const float AngleDifference =
		FMath::Abs(
			FMath::FindDeltaAngleDegrees(
				LastSentFacingYaw,
				SmoothedYaw
			)
		);

	if (
		FacingSyncElapsedTime >= FacingSyncInterval
		&& AngleDifference >= FacingSyncMinAngle
		)
	{
		FacingSyncElapsedTime = 0.0f;

		LastSentFacingYaw = SmoothedYaw;

		// 즉시 목표 각도를 보내는 것이 아니라
		// 부드럽게 회전한 현재 각도를 서버에 전송한다.
		ServerSetFacingYaw(SmoothedYaw);
	}
}


void ACatch_ItCharacter::ApplyFacingYaw(float NewFacingYaw)
{
	// Yaw 값을 정상적인 각도 범위로 정리
	const float NormalizedYaw =
		FRotator::NormalizeAxis(NewFacingYaw);


	// Top Down 캐릭터이므로 Pitch와 Roll은 사용하지 않고 Yaw만 적용한다.
	SetActorRotation(
		FRotator(
			0.0f,
			NormalizedYaw,
			0.0f
		)
	);
}


void ACatch_ItCharacter::ServerSetFacingYaw_Implementation(
	float NewFacingYaw
)

{
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}
	// 비정상적인 숫자가 들어오면 서버에서 무시 (근데 뭐가 비정상적인 숫자인지는 아직 모르겠음....)
	if (!FMath::IsFinite(NewFacingYaw))
	{
		return;
	}


	// 서버에서 사용할 Yaw 값을 정상 범위로 정리
	const float NormalizedYaw =
		FRotator::NormalizeAxis(NewFacingYaw);


	// Dedicated Server가 현재 캐릭터의 바라보는 방향 값을 저장한다.
	ReplicatedFacingYaw = NormalizedYaw;


	// 서버에 존재하는 캐릭터 Actor도
	// 같은 방향으로 회전시킨다.
	// 추후 공격이나 상호작용 판정을 서버에서 할 때
	// 캐릭터가 어느 방향을 보고 있는지 서버도 알아야 한다.
	ApplyFacingYaw(NormalizedYaw);
}


void ACatch_ItCharacter::OnRep_FacingYaw()
{
	// 직접 조종하는 캐릭터는 이미 회전 중이고.... 그걸 서버의 다른 캐릭터에게 적용시켜주면 된다.
	if (!IsLocallyControlled())
	{
		ApplyFacingYaw(ReplicatedFacingYaw);
	}
}


void ACatch_ItCharacter::InitializePlayerRole()
{

	// 현재 Character가 가지고 있는 PlayerState를 팀원이 만든 ACIPlayerState로 가져온다.
	ACIPlayerState* CIPlayerState =
		GetPlayerState<ACIPlayerState>();


	// PlayerState가 아직 준비되지 않았다면 종료
	if (!CIPlayerState)
	{
		return;
	}

	// PlayerRole이 변경되면 HandlePlayerRoleChanged()가 호출되도록 Delegate 연결
	CIPlayerState->OnPlayerRoleChanged.AddUniqueDynamic(
		this,
		&ACatch_ItCharacter::HandlePlayerRoleChanged
	);

	// 외형 변경 이벤트도 PlayerState에 연결한다.
	CIPlayerState->OnCharacterAppearanceChanged.AddUniqueDynamic(
		this,
		&ACatch_ItCharacter::HandleCharacterAppearanceChanged
	);

	// 이미 역할이 결정되어 있는 경우를 위해 현재 PlayerRole도 즉시 한 번 적용한다.
	HandlePlayerRoleChanged(CIPlayerState->PlayerRole);
}

void ACatch_ItCharacter::HandleCharacterAppearanceChanged(
	int32 NewCharacterId,
	int32 NewHairColorId
)
{
	// 역할이나 캐릭터 모델이 아직 결정되지 않았다면 적용하지 않는다.
	if (CurrentPlayerRole == ECIPlayerRole::None ||
		NewCharacterId == INDEX_NONE)
	{
		return;
	}

	// 외형 적용은 모든 클라이언트의 Blueprint에서 실행한다.
	BP_ApplyCharacterAppearance(
		CurrentPlayerRole,
		NewCharacterId,
		NewHairColorId
	);
}

void ACatch_ItCharacter::HandlePlayerRoleChanged(
	ECIPlayerRole NewRole
)
{
	CurrentPlayerRole = NewRole;

	// 역할 정보가 Character까지 정상적으로 전달되었는지 Output Log에서 확인하기 위한 로그.
	switch (CurrentPlayerRole)
	{
	case ECIPlayerRole::Police:

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Character Role] %s -> Police"),
			*GetName()
		);

		break;


	case ECIPlayerRole::Thief:

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Character Role] %s -> Thief"),
			*GetName()
		);

		break;


	default:

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Character Role] %s -> None"),
			*GetName()
		);

		break;
	}

	// 역할과 외형 데이터의 복제 순서가 달라도 정상 적용되도록 한다.
	// PlayerState가 이미 외형 정보를 가지고 있다면 즉시 적용한다.
	if (const ACIPlayerState* CIPlayerState =
		GetPlayerState<ACIPlayerState>())
	{
		HandleCharacterAppearanceChanged(
			CIPlayerState->CharacterAppearance.CharacterId,
			CIPlayerState->CharacterAppearance.HairColorId
		);
	}
}


// =====================================================
// 캐릭터 체력 시스템
// =====================================================

void ACatch_ItCharacter::ApplyHealthDamage(int32 DamageAmount)
{
	// 체력 변경은 Dedicated Server에서만 처리한다.
	if (!HasAuthority())
	{
		return;
	}

	// 피해량이 0 이하라면 체력을 변경하지 않는다.
	if (DamageAmount <= 0)
	{
		return;
	}

	// 이미 체력이 0이라면 추가 피해를 적용하지 않는다.
	if (CurrentHealth <= 0)
	{
		return;
	}

	// 피격 전 체력을 저장한다.
	const int32 PreviousHealthForHit = CurrentHealth;

	// 피해량만큼 체력을 감소시킨다.
	// 체력은 0보다 작아질 수 없다.
	CurrentHealth = FMath::Clamp(
		CurrentHealth - DamageAmount,
		0,
		MaxHealth
	);

	// 체력이 실제로 감소했고 탈락하지 않았다면
	// 모든 클라이언트에서 피격 애니메이션을 재생한다.
	if (CurrentHealth < PreviousHealthForHit &&
		CurrentHealth > 0)
	{
		MulticastPlayHitAnimation();
	}

	// 서버에서도 체력 변경 이벤트를 호출한다.
	// OnRep 함수는 서버에서 자동으로 호출되지 않기 때문이다.
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	// 변경된 체력을 클라이언트에 빠르게 전달하도록 요청한다.
	ForceNetUpdate();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Health] Damage Applied - %s : %d / %d"),
		*GetName(),
		CurrentHealth,
		MaxHealth
	);

	// 체력이 0이 되었을 때
	if (CurrentHealth == 0)
	{
		// 서버에서 탈락한 캐릭터의 이동을 즉시 정지한다.
		ApplyEliminationMovementLock();

		if (HasAuthority() && bVaultMoveInProgress)
		{
			FinishVaultMovement();
		}

		if (UCharacterMovementComponent* Movement =
			GetCharacterMovement())
		{
			Movement->RemoveRootMotionSource(CIVaultMotionName);
			Movement->StopMovementImmediately();
			Movement->DisableMovement();
		}

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Health] %s HP Reached Zero"),
			*GetName()
		);

		// 추후 사망, 기절 또는 게임 종료 시스템과 연결한다.
	}
}

void ACatch_ItCharacter::OnRep_CurrentHealth()
{
	// 서버에서 변경된 체력이 클라이언트에 복제되면 호출.
	// HUD에 현재 체력과 최대 체력을 전달.
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	// 서버에서 복제된 체력이 0이면 클라이언트에서도 이동을 정지한다.
	if (IsOutOfHealth())
	{
		ApplyEliminationMovementLock();
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Health] Replicated - %s : %d / %d"),
		*GetName(),
		CurrentHealth,
		MaxHealth
	);
}

bool ACatch_ItCharacter::IsOutOfHealth() const
{
	// 현재 체력이 0 이하라면 true를 반환한다.
	return CurrentHealth <= 0;
}

void ACatch_ItCharacter::ApplyEliminationMovementLock()
{
	// 체력이 남아 있다면 처리하지 않는다.
	if (!IsOutOfHealth())
	{
		return;
	}

	// 이동 중이었다면 즉시 정지한다.
	// 이후 새로운 이동 입력도 적용되지 않도록 MovementMode를 None으로 변경한다.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	// 아이템 교체를 기다리던 상태였다면 서버에서 취소한다.
	// 가구가 교체 대기 상태로 계속 잠기는 문제를 방지한다.
	if (HasAuthority())
	{
		if (UCIInventoryComponent* Inventory =
			FindComponentByClass<UCIInventoryComponent>())
		{
			if (Inventory->HasPendingReplacement())
			{
				Inventory->ServerRespondReplace(false);
			}
		}
	}
}

void ACatch_ItCharacter::OnAttack()
{
	// 탈락한 플레이어는 게임플레이 행동을 실행할 수 없다.
	if (IsOutOfHealth())
	{
		return;
	}

	// 자신이 조종하는 캐릭터만 입력 처리
	if (!IsLocallyControlled() || !GetWorld())
	{
		return;
	}

	// 첫 번째 클릭이 실제로 Character까지 도착했는지 확인하는 로그
	UE_LOG(LogTemp, Warning, TEXT("[Attack] LMB INPUT RECEIVED"));

	// 경찰 역할만 근접공격을 사용할 수 있다.
	if (CurrentPlayerRole != ECIPlayerRole::Police)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Attack] Local Rejected - Not Police"));
		return;
	}

	// 로컬에서도 공격 연출이 쿨다운 중에 반복되지 않도록 제한한다.
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	if (CurrentTime - LastLocalPoliceAttackTime < PoliceAttackCooldown)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Attack] Local Cooldown"));
		return;
	}

	// 마우스 좌표 계산에 실패했을 때 사용할 기본 방향
	// 기본 방향은 캐릭터 몸의 회전이 아닌 마지막으로 유효했던 마우스 목표 방향이다.
	float AttackAimYaw = LastValidMouseAimYaw;

	APlayerController* PC =
		Cast<APlayerController>(GetController());

	if (PC)
	{
		FVector MouseWorldLocation;
		FVector MouseWorldDirection;

		// 화면상의 마우스 위치를 월드 공간의 선으로 변환
		if (PC->DeprojectMousePositionToWorld(
			MouseWorldLocation,
			MouseWorldDirection))
		{
			// 캐릭터 높이의 수평면과 광선의 교차점 계산
			if (FMath::Abs(MouseWorldDirection.Z) >
				KINDA_SMALL_NUMBER)
			{
				const float RayDistance =
					(GetActorLocation().Z - MouseWorldLocation.Z)
					/ MouseWorldDirection.Z;

				if (RayDistance > 0.0f)
				{
					const FVector MouseWorldPoint =
						MouseWorldLocation
						+ MouseWorldDirection * RayDistance;

					FVector AimDirection =
						MouseWorldPoint - GetActorLocation();

					AimDirection.Z = 0.0f;

					// 마우스가 캐릭터 중심에 너무 가까우면
					// 기존 방향을 사용한다.
					// 이때 기존 방향은 마지막 유효 마우스 방향이다.
					if (AimDirection.SizeSquared() >
						FMath::Square(3.0f))
					{
						AttackAimYaw =
							AimDirection.Rotation().Yaw;

						LastValidMouseAimYaw = AttackAimYaw;
					}
				}
			}
		}
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Attack] Click Detected - AimYaw: %.1f"),
		AttackAimYaw
	);

	// 캐릭터의 회전 완료를 기다리지 않고 공격 요청
	// 클릭한 그 프레임에 먼저 로컬 공격 연출을 실행한다.
	LastLocalPoliceAttackTime = CurrentTime;
	ShowPoliceAttackVisual(AttackAimYaw);
	ServerTryAttack(AttackAimYaw);
}


void ACatch_ItCharacter::ServerTryAttack_Implementation(float AttackAimYaw)
{
	// 서버 확인
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	// 클라이언트에서 전달한 공격 각도가 유효한지 확인
	if (!FMath::IsFinite(AttackAimYaw))
	{
		return;
	}

	// 경찰 역할 확인
	const ACIPlayerState* State =
		GetPlayerState<ACIPlayerState>();

	if (!State || State->PlayerRole != ECIPlayerRole::Police)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Attack] Rejected - Not Police")
		);

		return;
	}

	// 공격 쿨다운 검사
	const float CurrentTime =
		GetWorld()->GetTimeSeconds();

	if (CurrentTime - LastPoliceAttackTime < PoliceAttackCooldown)
	{
		return;
	}

	// 공격 시점을 서버에서 기록한다.
	LastPoliceAttackTime = CurrentTime;

	// 공격 방향 계산
	// 기존 마우스 방향 회전 시스템에서
	// 서버에 적용된 캐릭터 정면 방향을 사용한다.
	// 위 두 줄은 이전 코드의 설명이고, 현재 판정은 아래 AttackAimYaw를 사용한다.
	// 서버에서 현재 바라보는 방향이 아니라
	// 클릭한 순간 전달된 마우스 방향으로 공격한다.
	const FVector AttackDirection =
		FRotator(
			0.0f,
			FRotator::NormalizeAxis(AttackAimYaw),
			0.0f
		).Vector();

	if (AttackDirection.IsNearlyZero())
	{
		return;
	}

	// 캐릭터 캡슐 중심을 공격 시작점으로 사용한다.
	const FVector Start = GetActorLocation();

	const FVector End =
		Start + AttackDirection * PoliceAttackDistance;

	// 공격 시각 효과 전송
	// 공격 범위에 적이 없어도 공격 동작은 재생한다.
	MulticastPlayPoliceAttack(AttackAimYaw);
	// 공격 충돌 판정
	FHitResult HitResult;

	// 자기 자신은 충돌 검사에서 제외한다.
	FCollisionQueryParams Params(
		SCENE_QUERY_STAT(PoliceAttack),
		false,
		this
	);

	Params.AddIgnoredActor(this);

	// 공격 범위를 구체 형태로 검사한다.
	const FCollisionShape AttackShape =
		FCollisionShape::MakeSphere(PoliceAttackRadius);

	const bool bHit = GetWorld()->SweepSingleByChannel(
		HitResult,
		Start,
		End,
		FQuat::Identity,
		ECC_Pawn,
		AttackShape,
		Params
	);

	// 공격 적중 확인
	if (!bHit)
	{
		UE_LOG(
			LogTemp,
			Log,
			TEXT("[Attack] Miss - No Target")
		);

		return;
	}

	// 충돌한 대상이 Catch_It 캐릭터인지 확인한다.
	ACatch_ItCharacter* HitCharacter =
		Cast<ACatch_ItCharacter>(HitResult.GetActor());

	if (!IsValid(HitCharacter) || HitCharacter == this)
	{
		UE_LOG(
			LogTemp,
			Log,
			TEXT("[Attack] Blocked - Not Character")
		);

		return;
	}

	// 공격 대상 역할 확인
	const ACIPlayerState* TargetState =
		HitCharacter->GetPlayerState<ACIPlayerState>();

	if (!TargetState ||
		TargetState->PlayerRole != ECIPlayerRole::Thief)
	{
		UE_LOG(
			LogTemp,
			Log,
			TEXT("[Attack] Blocked - Target Not Thief")
		);

		return;
	}

	// 공격 성공
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Attack] HIT! Police=%s / Thief=%s"),
		*GetName(),
		*HitCharacter->GetName()
	);

	HitCharacter->ApplyHealthDamage(1);


	// 실제 게임 규칙이 확정되면
	// 이 위치에서 해당 시스템을 호출한다.
}


void ACatch_ItCharacter::ShowPoliceAttackVisual(float AttackAimYaw)
{
	// Dedicated Server에는 화면이 없으므로 클라이언트에서만 연출한다.
	if (!GetWorld() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const FVector Start = GetActorLocation();

	// 서버 공격 판정과 같은 방향으로 표시
	const FVector AttackDirection =
		FRotator(
			0.0f,
			FRotator::NormalizeAxis(AttackAimYaw),
			0.0f
		).Vector();

	const FVector End =
		Start + AttackDirection * PoliceAttackDistance;

	// 공격 방향을 노란색 선으로 표시
	DrawDebugLine(
		GetWorld(),
		Start,
		End,
		FColor::Yellow,
		false,
		0.2f,
		0,
		3.0f
	);

	// 공격 끝 지점의 범위를 구체로 표시
	DrawDebugSphere(
		GetWorld(),
		End,
		PoliceAttackRadius,
		12,
		FColor::Orange,
		false,
		0.2f,
		0,
		2.0f
	);

	// Blueprint에서 공격 애니메이션을 연결할 수 있다.
	BP_PlayPoliceAttackVisual();
}


void ACatch_ItCharacter::MulticastPlayPoliceAttack_Implementation(float AttackAimYaw)
{
	// 공격한 로컬 플레이어는 이미 클릭 순간에 연출을 표시했다.
	// 소유 클라이언트의 중복 표시를 막는다.
	if (IsLocallyControlled())
	{
		return;
	}

	// 다른 클라이언트에서 서버가 승인한 공격을 재생한다.
	ShowPoliceAttackVisual(AttackAimYaw);
}


void ACatch_ItCharacter::OnVault()
{
	// 탈락한 플레이어는 게임플레이 행동을 실행할 수 없다.
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	// 자신이 조종하는 캐릭터에서만 입력 요청을 처리한다.
	if (!IsLocallyControlled())
	{
		return;
	}

	// 경찰의 요청은 서버에서 거부된다.
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Vault] Spacebar Pressed")
	);

	// 클라이언트에서 Dedicated Server로 창문 넘기 요청
	ServerTryVault();
}


void ACatch_ItCharacter::ServerTryVault_Implementation()
{
	// 서버에서만 실행한다.
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	// 서버의 최종 역할 확인
	const ACIPlayerState* State =
		GetPlayerState<ACIPlayerState>();

	if (!State || State->PlayerRole != ECIPlayerRole::Thief)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Vault] Server Rejected - Not Thief")
		);

		return;
	}


	// 연속 창문 넘기 제한
	const float CurrentTime =
		GetWorld()->GetTimeSeconds();

	if (
		CurrentTime - LastSuccessfulVaultTime
		< VaultCooldownSeconds
		)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Vault] Server Rejected - Cooldown")
		);

		return;
	}


	// 주변 창문 검색
	ACIVaultWindow* BestWindow = nullptr;

	// 가장 가까운 창문을 찾기 위한 거리
	float BestDistanceSquared =
		TNumericLimits<float>::Max();

	// 현재 서버 월드에 존재하는 CIVaultWindow 검색
	for (
		TActorIterator<ACIVaultWindow> It(GetWorld());
		It;
		++It
		)
	{
		ACIVaultWindow* Window = *It;

		if (!IsValid(Window))
		{
			continue;
		}

		// 해당 창문을 사용할 수 있는 거리에 있는지 확인
		if (!Window->IsWithinVaultRange(this))
		{
			continue;
		}

		// 가까운 창문을 우선 선택한다.
		const float DistanceSquared =
			FVector::DistSquared2D(
				GetActorLocation(),
				Window->GetActorLocation()
			);

		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			BestWindow = Window;
		}
	}

	// 사용할 창문이 없는 경우
	if (!BestWindow)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Vault] Server Rejected - No Window Nearby")
		);

		return;
	}


	// 창문 넘기 실행
	// 실제 넘기 가능 여부는 CIVaultWindow에서 검증한다.
	const bool bVaultSucceeded =
		BestWindow->TryVault(this);

	if (!bVaultSucceeded)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Vault] Server Rejected - Vault Failed")
		);

		return;
	}

	// 성공 후 쿨다운 적용
	LastSuccessfulVaultTime = CurrentTime;

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Vault] Server Approved - %s"),
		*BestWindow->GetName()
	);
}


void ACatch_ItCharacter::OnUseItem()
{
	// 탈락한 플레이어는 게임플레이 행동을 실행할 수 없다.
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	if (GetController() &&
		GetController()->IsMoveInputIgnored())
	{
		return;
	}
	// 경찰과 도둑 모두 사용할 수 있는 공통 입력
	// 실제 아이템 사용 및 인벤토리 확인은 추후 연결한다.
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[INPUT] Use Item - Left Ctrl")
	);

	if (UCIInventoryComponent* Inventory = FindComponentByClass<UCIInventoryComponent>())
	{
		Inventory->ServerUseItem(GetControlRotation().Vector());
	}
}


void ACatch_ItCharacter::OnInteract()
{
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	// 경찰과 도둑이 공통으로 사용하는 F키 입력
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[INPUT] Interact - F Key Pressed")
	);

	// 현재 캐릭터에 등록된 상호작용 컴포넌트를 검색한다.
	UCIInteractionComponent* Interaction =
		FindComponentByClass<UCIInteractionComponent>();

	// 상호작용 컴포넌트가 존재하지 않으면 실행하지 않는다.
	if (!Interaction)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Interaction] CIInteractionComponent Not Found")
		);

		return;
	}
	// 실제 대상 탐색 및 상호작용 처리는 컴포넌트가 담당한다.
	Interaction->TryInteract();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Interaction] TryInteract Called")
	);
}

// 서버에서 가구 수색이 승인되었을 때 호출한다.
void ACatch_ItCharacter::PlaySearchAnimationFromServer()
{
	// 서버에서만 애니메이션 재생 요청을 발생시킨다.
	if (!HasAuthority() || IsOutOfHealth())
	{
		return;
	}

	// 다른 플레이어의 화면에도 수색 애니메이션을 표시한다.
	MulticastPlaySearchAnimation();
}

// 모든 클라이언트에서 해당 캐릭터의 수색 애니메이션을 재생한다.
void ACatch_ItCharacter::MulticastPlaySearchAnimation_Implementation()
{
	// Dedicated Server에서는 시각적 애니메이션을 재생할 필요가 없다.
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BP_PlaySearchAnimation();
}

// 서버에서 전달받은 피격 애니메이션을 재생한다.
void ACatch_ItCharacter::MulticastPlayHitAnimation_Implementation()
{
	// Dedicated Server에서는 시각적 연출을 실행하지 않는다.
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Blueprint에서 피격 Montage를 재생한다.
	BP_PlayHitAnimation();
}

// 서버에서 승인한 창문 넘기 이동과 애니메이션을 실행한다.
void ACatch_ItCharacter::MulticastPlayVaultAnimation_Implementation(
	float Distance,
	float Height,
	float VaultYaw,
	float Duration)
{
	// Dedicated Server와 탈락한 캐릭터는 연출에서 제외한다.
	if (GetNetMode() == NM_DedicatedServer ||
		IsOutOfHealth())
	{
		return;
	}

	// 창문을 넘어가는 방향으로 캐릭터를 회전시킨다.
	ApplyFacingYaw(VaultYaw);

	// 자신이 조작하는 캐릭터에도 동일한 이동을 적용한다.
	if (!HasAuthority() && IsLocallyControlled())
	{
		LastSentFacingYaw = VaultYaw;

		ApplyVaultRootMotion(
			Distance,
			Height,
			VaultYaw,
			Duration
		);
	}

	// 기존 Blueprint의 창문 넘기 Montage를 재생한다.
	BP_PlayVaultAnimation();
}

void ACatch_ItCharacter::SetEscapeHoldAnimationFromServer(bool bStart)
{
	// 서버만 탈출구 상호작용 연출의 시작과 종료를 결정한다.
	if (!HasAuthority())
	{
		return;
	}

	// 탈락한 캐릭터는 새 탈출 행동을 시작할 수 없다.
	if (bStart && IsOutOfHealth())
	{
		return;
	}

	MulticastSetEscapeHoldAnimation(bStart);
}

void ACatch_ItCharacter::MulticastSetEscapeHoldAnimation_Implementation(
	bool bStart)
{
	// Dedicated Server에서는 시각적 연출을 실행하지 않는다.
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BP_SetEscapeHoldAnimation(bStart);
}

bool ACatch_ItCharacter::IsVaulting() const
{
	const UCharacterMovementComponent* Movement =
		GetCharacterMovement();

	return bVaultMoveInProgress ||
		(Movement && Movement->MovementMode == MOVE_Flying);
}

bool ACatch_ItCharacter::BeginVaultMovement(
	const FVector& Destination)
{
	// 실제 창문 넘기는 서버에서만 승인한다.
	if (!HasAuthority() ||
		IsOutOfHealth() ||
		IsVaulting())
	{
		return false;
	}

	UCharacterMovementComponent* Movement =
		GetCharacterMovement();

	if (!Movement || !Movement->IsMovingOnGround())
	{
		return false;
	}

	// 출발 위치와 착지 위치 저장
	VaultStartLocation = GetActorLocation();
	VaultTargetLocation = Destination;

	FVector Direction =
		VaultTargetLocation - VaultStartLocation;

	Direction.Z = 0.0f;

	const float Distance = Direction.Size2D();

	if (Distance <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	// 창문을 넘어가는 방향으로 캐릭터를 회전시킨다.
	const float VaultYaw = Direction.Rotation().Yaw;

	// 포물선 형태의 이동 적용
	if (!ApplyVaultRootMotion(
		Distance,
		VaultJumpHeight,
		VaultYaw,
		VaultMoveDuration))
	{
		return false;
	}

	bVaultMoveInProgress = true;

	ReplicatedFacingYaw = VaultYaw;

	// 이동이 비정상적으로 길어질 경우 종료하기 위한 시간
	VaultMovementTimeout =
		GetWorld()->GetTimeSeconds()
		+ VaultMoveDuration + 0.75f;

	// 다른 클라이언트에도 창문 넘기 연출을 전달한다.
	MulticastPlayVaultAnimation(
		Distance,
		VaultJumpHeight,
		VaultYaw,
		VaultMoveDuration
	);

	ForceNetUpdate();

	return true;
}

bool ACatch_ItCharacter::ApplyVaultRootMotion(
	float Distance,
	float Height,
	float VaultYaw,
	float Duration)
{
	UCharacterMovementComponent* Movement =
		GetCharacterMovement();

	if (!Movement || IsOutOfHealth())
	{
		return false;
	}

	// 이미 창문 넘기 이동이 적용된 경우 중복 실행하지 않는다.
	if (Movement->GetRootMotionSource(CIVaultMotionName).IsValid())
	{
		return true;
	}

	Movement->StopMovementImmediately();

	// 창문을 향해 캐릭터 회전
	ApplyFacingYaw(VaultYaw);

	// 점프 형태의 Root Motion Source 생성
	TSharedPtr<FRootMotionSource_JumpForce> VaultMotion =
		MakeShared<FRootMotionSource_JumpForce>();

	VaultMotion->InstanceName = CIVaultMotionName;
	VaultMotion->AccumulateMode =
		ERootMotionAccumulateMode::Override;

	VaultMotion->Priority = 1000;
	VaultMotion->Duration = Duration;
	VaultMotion->Distance = Distance;
	VaultMotion->Height = Height;
	VaultMotion->Rotation = FRotator(0.0f, VaultYaw, 0.0f);
	VaultMotion->bDisableTimeout = false;

	// 창문 넘기가 끝나면 이동 속도를 초기화한다.
	VaultMotion->FinishVelocityParams.Mode =
		ERootMotionFinishVelocityMode::SetVelocity;

	VaultMotion->FinishVelocityParams.SetVelocity =
		FVector::ZeroVector;

	const uint16 MotionId =
		Movement->ApplyRootMotionSource(VaultMotion);

	if (MotionId == 0)
	{
		return false;
	}

	// 창문을 넘는 동안에는 공중 이동을 허용한다.
	Movement->SetMovementMode(MOVE_Flying);

	return true;
}

void ACatch_ItCharacter::OnMovementModeChanged(
	EMovementMode PrevMovementMode,
	uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(
		PrevMovementMode,
		PreviousCustomMode
	);

	UCharacterMovementComponent* Movement =
		GetCharacterMovement();

	if (!Movement)
	{
		return;
	}

	// 창문 넘기 시작
	if (Movement->MovementMode == MOVE_Flying)
	{
		if (!bVaultPlaneSuspended)
		{
			bSavedPlaneConstraint =
				Movement->bConstrainToPlane;

			Movement->SetPlaneConstraintEnabled(false);

			bVaultPlaneSuspended = true;
		}
	}
	// 창문 넘기 종료
	else if (bVaultPlaneSuspended)
	{
		Movement->RemoveRootMotionSource(CIVaultMotionName);

		// 착지에 실패하여 떨어지는 중이라면
		// 지면에 도착할 때까지 높이 이동을 허용한다.
		if (Movement->MovementMode != MOVE_Falling)
		{
			Movement->SetPlaneConstraintEnabled(
				bSavedPlaneConstraint
			);

			bVaultPlaneSuspended = false;
		}
	}
}

void ACatch_ItCharacter::UpdateVaultMovement()
{
	if (!HasAuthority() || !bVaultMoveInProgress)
	{
		return;
	}

	UCharacterMovementComponent* Movement =
		GetCharacterMovement();

	if (!Movement)
	{
		return;
	}

	const TSharedPtr<FRootMotionSource> VaultMotion =
		Movement->GetRootMotionSource(CIVaultMotionName);

	// 이동 완료 또는 제한 시간 초과 여부 확인
	if (IsOutOfHealth() ||
		!VaultMotion.IsValid() ||
		VaultMotion->Status.HasFlag(
			ERootMotionSourceStatusFlags::Finished) ||
		GetWorld()->GetTimeSeconds() >= VaultMovementTimeout)
	{
		FinishVaultMovement();
	}
}

void ACatch_ItCharacter::FinishVaultMovement()
{
	if (!HasAuthority() || !bVaultMoveInProgress)
	{
		return;
	}

	bVaultMoveInProgress = false;

	UCharacterMovementComponent* Movement =
		GetCharacterMovement();

	if (!Movement)
	{
		return;
	}

	// 창문 넘기 이동 제거
	Movement->RemoveRootMotionSource(CIVaultMotionName);
	Movement->StopMovementImmediately();

	bool bLandingValid = false;

	// 현재 캐릭터 위치를 가져온다.
	const FVector CurrentLocation = GetActorLocation();

	// 높이를 제외한 수평 방향의 착지 위치 오차를 계산한다.
	const float LandingDistanceSquared =
		FVector::DistSquared2D(
			CurrentLocation,
			VaultTargetLocation
		);

	// 출발 위치보다 착지 위치에 가까운지 확인한다.
	const bool bNearDestination =
		LandingDistanceSquared <
		FVector::DistSquared2D(
			CurrentLocation,
			VaultStartLocation
		);

	// 지나치게 큰 높이 차이가 발생했는지 확인한다.
	const bool bValidHeight =
		FMath::Abs(CurrentLocation.Z - VaultTargetLocation.Z)
		<= VaultJumpHeight + 25.0f;

	// 착지 위치에 충분히 가까워졌다면 위치를 보정한다.
	if (bNearDestination &&
		bValidHeight &&
		LandingDistanceSquared <= FMath::Square(40.0f))
	{
		bLandingValid = TeleportTo(
			VaultTargetLocation,
			GetActorRotation(),
			false,
			false
		);
	}

	// 이동 중 장애물에 막혔다면
	// 반대편으로 강제 이동시키지 않고 출발 위치 복귀를 시도한다.
	if (!bLandingValid)
	{
		bLandingValid = TeleportTo(
			VaultStartLocation,
			GetActorRotation(),
			false,
			false
		);
	}

	// 탈락한 플레이어는 이동을 복구하지 않는다.
	if (IsOutOfHealth())
	{
		Movement->DisableMovement();
	}
	else
	{
		Movement->SetMovementMode(
			bLandingValid ? MOVE_Walking : MOVE_Falling
		);
	}

	ForceNetUpdate();
}