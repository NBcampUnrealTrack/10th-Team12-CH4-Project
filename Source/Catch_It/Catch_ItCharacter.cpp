// Copyright Epic Games, Inc. All Rights Reserved.

/**
 * Ctrl + F로 아래 항목을 검색하삼~
 *
 * [01] 창문 넘기 공통 식별자
 * [02] 생성자 및 엔진 기본 함수
 * [03] 플레이어 시야 데이터 및 갱신
 * [04] Enhanced Input
 * [05] 네트워크 복제 설정
 * [06] 상호작용 입력 해제
 * [07] WASD 이동
 * [08] 마우스 방향 회전 / 네트워크 동기화
 * [09] 플레이어 역할 및 외형
 * [10] 플레이어 체력 / 동기화 및 탈락 처리
 * [11] 경찰 근접 공격
 * [12] 창문 넘기 입력 및 서버 검증
 * [13] 아이템 / 상호작용
 * [14] 가구 수색 애니메이션
 * [15] 피격 애니메이션
 * [16] 창문 넘기 애니메이션 및 소유 클라이언트 이동
 * [17] 탈출구 상호작용 연출
 * [18] 창문 넘기 이동 및 착지 처리
 */

#include "Catch_ItCharacter.h"
#include "UI/CIGameAudio.h"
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
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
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

//------------------------[01] 창문 넘기 공통 식별자------------------------

 // 창문 넘기 Root Motion Source의 중복 검사, 조회 및 제거에 사용한다.
static const FName CIVaultMotionName(TEXT("CI_Vault"));


//------------------------[02] 생성자 및 엔진 기본 함수------------------------


ACatch_ItCharacter::ACatch_ItCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCICharacterMovementComponent>(
		ACharacter::CharacterMovementComponentName
	)
	)
{
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	// 마우스 방향 회전과 충돌하지 않도록 기본 자동 회전을 비활성화한다.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 640.0f, 0.0f);

	// 평면 이동 제한을 사용하며, 창문을 넘는 동안에는 일시적으로 해제한다.
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;

	bReplicates = true;
	SetReplicateMovement(true);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);

	// 캐릭터가 회전해도 카메라의 방향은 유지한다.
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->TargetArmLength = 800.0f;
	CameraBoom->SetRelativeRotation(
		FRotator(-60.0f, 0.0f, 0.0f)
	);

	// 장애물에 따라 카메라 거리가 자동으로 변경되지 않도록 한다.
	CameraBoom->bDoCollisionTest = false;

	TopDownCameraComponent =
		CreateDefaultSubobject<UCameraComponent>(
			TEXT("TopDownCamera")
		);

	TopDownCameraComponent->SetupAttachment(
		CameraBoom,
		USpringArmComponent::SocketName
	);

	TopDownCameraComponent->bUsePawnControlRotation = false;

	// 매 프레임 회전, 시야 및 창문 넘기 진행 상태를 갱신한다.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// 기본 에셋 참조를 유지하여 패키징 대상에 시야 머티리얼을 포함한다.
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

	// 체력의 초기값과 변경은 서버에서 관리한다.
	if (HasAuthority())
	{
		MaxHealth = FMath::Max(1, MaxHealth);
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

	// 회전 동기화 기준과 마우스 좌표 계산 실패 시 사용할 공격 방향을 초기화한다.
	LastSentFacingYaw = GetActorRotation().Yaw;
	LastValidMouseAimYaw = LastSentFacingYaw;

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

	// 서버에서 컨트롤러가 연결된 이후 역할 및 외형 이벤트를 연결한다.
	InitializePlayerRole();
}

void ACatch_ItCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// 클라이언트에 PlayerState가 복제된 시점에도 역할 정보를 연결한다.
	InitializePlayerRole();
}

void ACatch_ItCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateVaultMovement();

	// 마우스 입력은 해당 캐릭터를 조종하는 로컬 플레이어만 계산한다.
	if (IsLocallyControlled())
	{
		UpdateMouseFacing(DeltaSeconds);
	}

	// 회전이 적용된 이후의 방향으로 시야를 갱신한다.
	UpdateVisionMask();
}

void ACatch_ItCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveVisionMask();

	Super::EndPlay(EndPlayReason);
}


//------------------------[03] 플레이어 시야 데이터 및 갱신------------------------

void ACatch_ItCharacter::UpdateVisionMask()
{
	const APlayerController* LocalController = Cast<APlayerController>(GetController());

	// 전용 서버와 다른 플레이어의 캐릭터에는 화면 효과를 적용하지 않는다.
	if (GetNetMode() == NM_DedicatedServer || !LocalController || !LocalController->IsLocalController())
	{
		RemoveVisionMask();
		return;
	}

	// 서버에서 복제된 경기 단계가 Chasing일 때만 시야를 제한한다.
	// 준비 또는 종료 단계로 전환되면 기존 효과를 해제한다.
	const ACIGameStateBase* MatchState = GetWorld()->GetGameState<ACIGameStateBase>();
	if (!IsValid(MatchState) || MatchState->Phase != ECIMatchPhase::Chasing)
	{
		RemoveVisionMask();
		return;
	}

	if (!TopDownCameraComponent || !VisionMaskMaterial)
	{
		return;
	}

	// BeginPlay 이후 소유권이 연결되는 경우에도 최초 적용 시 생성한다.
	if (!VisionMaskInstance)
	{
		VisionMaskInstance = UMaterialInstanceDynamic::Create(VisionMaskMaterial, this);
		if (!VisionMaskInstance)
		{
			return;
		}

		TopDownCameraComponent->AddOrUpdateBlendable(VisionMaskInstance, 1.0f);
	}

	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();

	// 머티리얼에 시야의 중심, 방향, 범위 및 경계 흐림 폭을 전달한다.
	VisionMaskInstance->SetVectorParameterValue(TEXT("VisionOrigin"), FLinearColor(Origin.X, Origin.Y, Origin.Z, 0.0f));
	VisionMaskInstance->SetVectorParameterValue(TEXT("VisionForward"), FLinearColor(Forward.X, Forward.Y, 0.0f, 0.0f));
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionNearRadius"), FMath::Max(0.0f, VisionNearRadius));
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionForwardDistance"), FMath::Max(0.0f, VisionForwardDistance));
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionEdgeSoftness"), FMath::Max(0.0f, VisionEdgeSoftness));

	UpdateVisionOcclusion(Origin, Forward);
}

void ACatch_ItCharacter::UpdateVisionOcclusion(const FVector& Origin, const FVector& Forward)
{
	const int32 SampleCount = FMath::Clamp(VisionTraceSamples, 33, 721);
	const float TraceRange = FMath::Max(1.0f, VisionForwardDistance);
	const float CircleRange = FMath::Max(1.0f, VisionNearRadius);

	// 첫 행은 전방 90도, 둘째 행은 주변 360도의 충돌 데이터를 저장한다.
	VisionTraceData.SetNumUninitialized(SampleCount * 2);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerVision), true, this);

	// Pawn과 부착 액터를 제외하여 캐릭터나 장비가 시야를 가리지 않도록 한다.
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		Params.AddIgnoredActor(*It);

		TArray<AActor*> AttachedActors;
		It->GetAttachedActors(AttachedActors, true, true);
		Params.AddIgnoredActors(AttachedActors);
	}

	const FVector TraceStart = Origin + FVector(0.0f, 0.0f, VisionTraceHeightOffset);
	VisionMaskInstance->SetScalarParameterValue(TEXT("VisionTraceHeight"), TraceStart.Z);

	// 가구는 앞면이 아닌 반대편 끝부터 가림. 작은 장식 대신 태그가 붙은 박스만 사용함
	const auto EncodeTrace = [&TraceStart](const FHitResult& Hit, bool bBlocked,
		const FVector& Ray, float Range)
	{
		const UPrimitiveComponent* Component = Hit.GetComponent();
		if (bBlocked && Component && Component->GetOwner() &&
			Component->GetOwner()->ActorHasTag(TEXT("VisionFurniture")))
		{
			const FBox Box = Component->Bounds.GetBox();
			float ExitDistance = Range;
			for (int32 Axis = 0; Axis < 2; ++Axis)
			{
				if (!FMath::IsNearlyZero(Ray[Axis]))
				{
					const double Edge = Ray[Axis] > 0.0 ? Box.Max[Axis] : Box.Min[Axis];
					ExitDistance = FMath::Min(ExitDistance,
						static_cast<float>((Edge - TraceStart[Axis]) / Ray[Axis]));
				}
			}
			// GBA=(0,0,1)은 단위 법선으로 나올 수 없는 가구 전용 표시임. R에는 뒷면 거리 저장함
			return FLinearColor(FMath::Clamp(ExitDistance / Range, 0.0f, 1.0f), 0.0f, 0.0f, 1.0f);
		}
		const float Distance = bBlocked ? FMath::Max(0.0f, Hit.Distance) : Range;
		const FVector Normal = bBlocked ? Hit.ImpactNormal.GetSafeNormal() : FVector::ZeroVector;
		return FLinearColor(FMath::Clamp(Distance / Range, 0.0f, 1.0f),
			Normal.X * 0.5f + 0.5f, Normal.Y * 0.5f + 0.5f, Normal.Z * 0.5f + 0.5f);
	};

	const FVector Side(-Forward.Y, Forward.X, 0.0f);
	for (int32 Index = 0; Index < SampleCount; ++Index)
	{
		// 전방 시야는 좌우 45도 끝점을 포함하여 검사한다.
		const float Angle = FMath::DegreesToRadians(-45.0f + 90.0f * Index / (SampleCount - 1));
		const FVector RayDirection = Forward * FMath::Cos(Angle) + Side * FMath::Sin(Angle);

		FHitResult Hit;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(
			Hit, TraceStart, TraceStart + RayDirection * TraceRange, VisionTraceChannel, Params);

		VisionTraceData[Index] = EncodeTrace(Hit, bBlocked, RayDirection, TraceRange);

		// 주변 시야는 월드 XY 평면 전체를 검사한다.
		// 원형으로 이어지는 데이터이므로 360도 끝점은 중복하지 않는다.
		const float CircleAngle = 2.0f * PI * Index / SampleCount;
		const FVector CircleDirection(FMath::Cos(CircleAngle), FMath::Sin(CircleAngle), 0.0f);

		FHitResult CircleHit;
		const bool bCircleBlocked = GetWorld()->LineTraceSingleByChannel(
			CircleHit, TraceStart, TraceStart + CircleDirection * CircleRange, VisionTraceChannel, Params);

		VisionTraceData[SampleCount + Index] = EncodeTrace(CircleHit, bCircleBlocked, CircleDirection, CircleRange);
	}

	// 검사 개수가 변경된 경우에만 렌더 타깃을 다시 생성한다.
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

		// 색상이 아닌 수치 데이터이므로 감마 보정, 보간 및 밉맵을 사용하지 않는다.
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
		// 기존 리소스를 재사용하여 거리와 법선 데이터를 갱신한다.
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

	// 검사 결과 하나를 텍스처의 한 픽셀에 기록한다.
	for (int32 Index = 0; Index < VisionTraceData.Num(); ++Index)
	{
		const FLinearColor& TraceData = VisionTraceData[Index];
		Canvas->K2_DrawTexture(nullptr, FVector2D(Index % Width, Index / Width), FVector2D(1.0f, 1.0f),
			FVector2D::ZeroVector, FVector2D::UnitVector, TraceData, BLEND_Opaque);
	}
}

void ACatch_ItCharacter::RemoveVisionMask()
{
	// 갱신 이벤트 연결과 임시 리소스 참조를 해제한다.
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

//------------------------[04] Enhanced Input------------------------

void ACatch_ItCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent =
		Cast<UEnhancedInputComponent>(PlayerInputComponent);

	if (!EnhancedInputComponent)
	{
		return;
	}

	// 이동은 Triggered로 지속 처리하고, 단발 행동은 Started에 연결한다.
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

	if (VaultAction)
	{
		EnhancedInputComponent->BindAction(
			VaultAction,
			ETriggerEvent::Started,
			this,
			&ACatch_ItCharacter::OnVault
		);
	}

	if (UseItemAction)
	{
		EnhancedInputComponent->BindAction(
			UseItemAction,
			ETriggerEvent::Started,
			this,
			&ACatch_ItCharacter::OnUseItem
		);
	}

	if (InteractAction)
	{
		EnhancedInputComponent->BindAction(
			InteractAction,
			ETriggerEvent::Started,
			this,
			&ACatch_ItCharacter::OnInteract
		);
	}

	// 키 해제와 입력 취소 모두 진행 중인 상호작용을 중단한다.
	EnhancedInputComponent->BindAction(
		InteractAction,
		ETriggerEvent::Completed,
		this,
		&ACatch_ItCharacter::OnInteractReleased
	);

	EnhancedInputComponent->BindAction(
		InteractAction,
		ETriggerEvent::Canceled,
		this,
		&ACatch_ItCharacter::OnInteractReleased
	);
}

//------------------------[05] 네트워크 복제 설정------------------------

void ACatch_ItCharacter::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 소유 클라이언트는 직접 회전하므로 회전값 복제 대상에서 제외한다.
	DOREPLIFETIME_CONDITION(
		ACatch_ItCharacter,
		ReplicatedFacingYaw,
		COND_SkipOwner
	);

	DOREPLIFETIME(ACatch_ItCharacter, CurrentHealth);
}

//------------------------[06] 상호작용 입력 해제------------------------

void ACatch_ItCharacter::OnInteractReleased()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	// 입력 해제에 따른 실제 취소 처리는 상호작용 컴포넌트에 위임한다.
	if (UCIInteractionComponent* Interaction =
		FindComponentByClass<UCIInteractionComponent>())
	{
		Interaction->StopInteract();
	}
}

//------------------------[07] WASD 이동------------------------

void ACatch_ItCharacter::Move(const FInputActionValue& Value)
{
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	const FVector2D MovementVector = Value.Get<FVector2D>();

	if (!TopDownCameraComponent)
	{
		return;
	}

	// 카메라의 수평 회전만 사용하여 화면 기준 이동 방향을 계산한다.
	const FRotator CameraRotation =
		TopDownCameraComponent->GetComponentRotation();

	const FRotator CameraYawRotation(
		0.0f,
		CameraRotation.Yaw,
		0.0f
	);

	const FVector ForwardDirection =
		FRotationMatrix(CameraYawRotation).GetUnitAxis(EAxis::X);

	const FVector RightDirection =
		FRotationMatrix(CameraYawRotation).GetUnitAxis(EAxis::Y);

	if (!FMath::IsNearlyZero(MovementVector.Y))
	{
		AddMovementInput(
			ForwardDirection,
			MovementVector.Y
		);
	}

	if (!FMath::IsNearlyZero(MovementVector.X))
	{
		AddMovementInput(
			RightDirection,
			MovementVector.X
		);
	}
}


//------------------------[08] 마우스 방향 회전 / 네트워크 동기화------------------------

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

	// 초당 최대 회전 각도와 조준 방향 계산에 필요한 최소 거리(cm)
	constexpr float TurnSpeed = 1800.0f;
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

	// 수평면과 평행한 광선은 교차점 계산에서 제외한다.
	if (FMath::IsNearlyZero(MouseWorldDirection.Z))
	{
		return;
	}

	// 마우스 광선과 캐릭터 중심 높이의 수평면이 만나는 지점을 구한다.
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

	// 마우스가 캐릭터 중심에 가까울 때 발생하는 방향 흔들림을 방지한다.
	if (FacingDirection.SizeSquared() <
		FMath::Square(MinAimDistance))
	{
		return;
	}

	const float TargetYaw =
		FacingDirection.Rotation().Yaw;

	// 공격은 몸의 회전 완료를 기다리지 않고 마우스 목표 방향을 사용한다.
	LastValidMouseAimYaw = TargetYaw;

	const float CurrentYaw =
		GetActorRotation().Yaw;

	const float DeltaYaw =
		FMath::FindDeltaAngleDegrees(
			CurrentYaw,
			TargetYaw
		);

	// 프레임 시간에 비례해 회전량을 제한한다.
	const float MaxRotationStep =
		TurnSpeed * FMath::Max(DeltaSeconds, 0.0f);

	const float RotationStep =
		FMath::Clamp(
			DeltaYaw,
			-MaxRotationStep,
			MaxRotationStep
		);

	const float SmoothedYaw =
		FRotator::NormalizeAxis(
			CurrentYaw + RotationStep
		);

	ApplyFacingYaw(SmoothedYaw);

	// 전송 간격과 최소 각도 차이를 모두 만족할 때만 서버에 전달한다.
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

		// 목표 각도 대신 실제로 적용한 회전 각도를 동기화한다.
		ServerSetFacingYaw(SmoothedYaw);
	}
}

void ACatch_ItCharacter::ApplyFacingYaw(float NewFacingYaw)
{
	const float NormalizedYaw =
		FRotator::NormalizeAxis(NewFacingYaw);

	// 탑뷰 캐릭터는 수평 회전만 적용한다.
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

	// NaN과 무한대는 유효한 회전값이 아니므로 거부한다.
	if (!FMath::IsFinite(NewFacingYaw))
	{
		return;
	}

	const float NormalizedYaw =
		FRotator::NormalizeAxis(NewFacingYaw);

	// 복제할 값과 서버 액터의 실제 회전을 함께 갱신한다.
	ReplicatedFacingYaw = NormalizedYaw;
	ApplyFacingYaw(NormalizedYaw);
}

void ACatch_ItCharacter::OnRep_FacingYaw()
{
	// 다른 플레이어의 캐릭터에 서버에서 복제된 회전을 적용한다.
	if (!IsLocallyControlled())
	{
		ApplyFacingYaw(ReplicatedFacingYaw);
	}
}

//------------------------[09] 플레이어 역할 및 외형------------------------

void ACatch_ItCharacter::InitializePlayerRole()
{
	ACIPlayerState* CIPlayerState =
		GetPlayerState<ACIPlayerState>();

	if (!CIPlayerState)
	{
		return;
	}

	// 여러 초기화 경로에서 호출되므로 중복 바인딩을 방지한다.
	CIPlayerState->OnPlayerRoleChanged.AddUniqueDynamic(
		this,
		&ACatch_ItCharacter::HandlePlayerRoleChanged
	);

	CIPlayerState->OnCharacterAppearanceChanged.AddUniqueDynamic(
		this,
		&ACatch_ItCharacter::HandleCharacterAppearanceChanged
	);

	// 이벤트 연결 이전에 역할이 확정된 경우에도 현재 값을 적용한다.
	HandlePlayerRoleChanged(CIPlayerState->PlayerRole);
}

void ACatch_ItCharacter::HandleCharacterAppearanceChanged(
	int32 NewCharacterId,
	int32 NewHairColorId
)
{
	if (CurrentPlayerRole == ECIPlayerRole::None ||
		NewCharacterId == INDEX_NONE)
	{
		return;
	}

	// 메시와 머티리얼 적용은 Blueprint에 위임한다.
	// NewHairColorId는 기존 호출 구조를 유지하기 위해 전달하지만,
	// 경찰 랜덤 색상 변경에는 사용하지 않는다.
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

	// 역할과 외형 정보의 복제 순서가 달라도 적용되도록 외형을 다시 확인한다.
	if (const ACIPlayerState* CIPlayerState =
		GetPlayerState<ACIPlayerState>())
	{
		HandleCharacterAppearanceChanged(
			CIPlayerState->CharacterAppearance.CharacterId,
			CIPlayerState->CharacterAppearance.HairColorId
		);
	}
}


//------------------------[10] 플레이어 체력 / 동기화 및 탈락 처리------------------------

void ACatch_ItCharacter::ApplyHealthDamage(int32 DamageAmount)
{
	// 체력 변경 권한은 서버에만 있다.
	if (!HasAuthority())
	{
		return;
	}

	if (DamageAmount <= 0)
	{
		return;
	}

	if (CurrentHealth <= 0)
	{
		return;
	}

	const int32 PreviousHealthForHit = CurrentHealth;

	CurrentHealth = FMath::Clamp(
		CurrentHealth - DamageAmount,
		0,
		MaxHealth
	);

	// 피해를 받은 뒤 생존한 경우에만 피격 애니메이션을 재생한다.
	// 서버에서 체력이 실제로 줄었을 때만 피격음을 보냄. 마지막 타격도 포함함
	if (CurrentHealth < PreviousHealthForHit) MulticastPlayDamageSound();

	if (CurrentHealth < PreviousHealthForHit &&
		CurrentHealth > 0)
	{
		MulticastPlayHitAnimation();
	}

	// 서버에서는 OnRep가 자동 호출되지 않으므로 직접 변경 이벤트를 전달한다.
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	ForceNetUpdate();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Health] Damage Applied - %s : %d / %d"),
		*GetName(),
		CurrentHealth,
		MaxHealth
	);

	if (CurrentHealth == 0)
	{
		ApplyEliminationMovementLock();

		// 창문 넘기 도중 탈락한 경우 진행 상태와 이동 소스를 함께 정리한다.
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
	}
}

void ACatch_ItCharacter::OnRep_CurrentHealth()
{
	// 복제된 체력으로 HUD를 갱신하고 탈락 상태를 반영한다.
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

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
	return CurrentHealth <= 0;
}

void ACatch_ItCharacter::ApplyEliminationMovementLock()
{
	if (!IsOutOfHealth())
	{
		return;
	}

	// 현재 속도를 제거하고 이후 이동도 비활성화한다.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	// 탈락한 캐릭터의 충돌 비활성화
	// 다른 플레이어가 탈락한 캐릭터를 통과할 수 있도록
	// 캡슐 컴포넌트의 충돌을 비활성화한다.
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// 캐릭터 메시의 충돌을 비활성화한다.
	// 탈락 애니메이션과 외형은 유지한다.
	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// 아이템 교체 대기를 취소하여 가구가 잠긴 상태로 남지 않도록 한다.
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


//------------------------[11] 경찰 근접 공격------------------------


void ACatch_ItCharacter::OnAttack()
{
	if (IsOutOfHealth())
	{
		return;
	}

	if (!IsLocallyControlled() || !GetWorld())
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[Attack] LMB INPUT RECEIVED"));

	if (CurrentPlayerRole != ECIPlayerRole::Police)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Attack] Local Rejected - Not Police"));
		return;
	}

	// 서버 판정과 별도로 로컬 공격 연출의 반복 실행을 제한한다.
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	if (CurrentTime - LastLocalPoliceAttackTime < PoliceAttackCooldown)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Attack] Local Cooldown"));
		return;
	}

	// 이번 클릭의 방향 계산에 실패하면 마지막 유효 마우스 방향을 사용한다.
	float AttackAimYaw = LastValidMouseAimYaw;

	APlayerController* PC =
		Cast<APlayerController>(GetController());

	if (PC)
	{
		FVector MouseWorldLocation;
		FVector MouseWorldDirection;

		if (PC->DeprojectMousePositionToWorld(
			MouseWorldLocation,
			MouseWorldDirection))
		{
			// 클릭 시점의 광선과 캐릭터 높이의 수평면 사이 교차점을 구한다.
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

					// 중심에 너무 가까운 입력은 무시하고 기존 유효 방향을 유지한다.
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

	// 입력 반응을 위해 연출은 즉시 실행하고, 실제 적중 판정은 서버에 요청한다.
	LastLocalPoliceAttackTime = CurrentTime;
	ShowPoliceAttackVisual(AttackAimYaw);
	ServerTryAttack(AttackAimYaw);
}

void ACatch_ItCharacter::ServerTryAttack_Implementation(float AttackAimYaw)
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	if (!FMath::IsFinite(AttackAimYaw))
	{
		return;
	}

	// 역할은 클라이언트 캐시 대신 서버의 PlayerState를 기준으로 검증한다.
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

	const float CurrentTime =
		GetWorld()->GetTimeSeconds();

	if (CurrentTime - LastPoliceAttackTime < PoliceAttackCooldown)
	{
		return;
	}

	// 적중 여부와 관계없이 승인한 공격에는 쿨다운을 적용한다.
	LastPoliceAttackTime = CurrentTime;

	// 몸의 현재 회전 대신 클릭 순간 전달된 마우스 방향으로 판정한다.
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

	const FVector Start = GetActorLocation();

	const FVector End =
		Start + AttackDirection * PoliceAttackDistance;

	// 공격 대상이 없어도 다른 클라이언트에 공격 연출을 전달한다.
	MulticastPlayPoliceAttack(AttackAimYaw);

	FHitResult HitResult;

	FCollisionQueryParams Params(
		SCENE_QUERY_STAT(PoliceAttack),
		false,
		this
	);

	Params.AddIgnoredActor(this);

	const FCollisionShape AttackShape =
		FCollisionShape::MakeSphere(PoliceAttackRadius);

	// 공격 방향으로 구체를 이동시키며 첫 차단 충돌을 검사한다.
	const bool bHit = GetWorld()->SweepSingleByChannel(
		HitResult,
		Start,
		End,
		FQuat::Identity,
		ECC_Pawn,
		AttackShape,
		Params
	);

	if (!bHit)
	{
		UE_LOG(
			LogTemp,
			Log,
			TEXT("[Attack] Miss - No Target")
		);
		return;
	}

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

	// 충돌 대상이 도둑인 경우에만 피해를 적용한다.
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

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Attack] HIT! Police=%s / Thief=%s"),
		*GetName(),
		*HitCharacter->GetName()
	);

	HitCharacter->ApplyHealthDamage(1);
}

float ACatch_ItCharacter::GetPoliceAttackMovementMultiplier() const
{
	// 경찰에게만 공격 후딜레이를 적용한다.
	if (CurrentPlayerRole != ECIPlayerRole::Police || !GetWorld())
	{
		return 1.0f;
	}

	// 서버와 소유 클라이언트에서 각각 공격 시간을 기준으로 계산한다.
	if (!HasAuthority() && !IsLocallyControlled())
	{
		return 1.0f;
	}

	const float LastAttackTime =
		HasAuthority()
		? LastPoliceAttackTime
		: LastLocalPoliceAttackTime;

	const float ElapsedTime =
		GetWorld()->GetTimeSeconds() - LastAttackTime;

	// 공격 후딜레이 동안 이동속도를 감소시킨다.
	if (ElapsedTime >= 0.0f &&
		ElapsedTime < PoliceAttackSlowDuration)
	{
		return PoliceAttackSpeedMultiplier;
	}

	// 후딜레이가 종료되면 정상 이동속도를 사용한다.
	return 1.0f;
}

void ACatch_ItCharacter::ShowPoliceAttackVisual(float AttackAimYaw)
{
	// Dedicated Server에서는 시각적 연출을 실행하지 않는다.
	if (!GetWorld() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// 기존 로컬 예측/멀티캐스트 경로를 따라 화면마다 한 번만 재생함
	UCIGameAudio::PlayBatonSwingAtLocation(this, GetActorLocation());

	// Blueprint에서 경찰 공격 애니메이션을 재생한다.
	BP_PlayPoliceAttackVisual();
}

void ACatch_ItCharacter::MulticastPlayPoliceAttack_Implementation(float AttackAimYaw)
{
	// 소유 플레이어는 입력 시 이미 연출을 실행했으므로 중복 재생하지 않는다.
	if (IsLocallyControlled())
	{
		return;
	}

	ShowPoliceAttackVisual(AttackAimYaw);
}


//------------------------[12] 창문 넘기 입력 및 서버 검증------------------------


void ACatch_ItCharacter::OnVault()
{
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	if (!IsLocallyControlled())
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Vault] Spacebar Pressed")
	);

	// 역할, 거리 및 사용 가능 여부는 서버에서 검증한다.
	ServerTryVault();
}

void ACatch_ItCharacter::ServerTryVault_Implementation()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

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

	ACIVaultWindow* BestWindow = nullptr;

	float BestDistanceSquared =
		TNumericLimits<float>::Max();

	// 사용 범위 안에 있는 창문 중 수평 거리가 가장 가까운 창문을 선택한다.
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

		if (!Window->IsWithinVaultRange(this))
		{
			continue;
		}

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

	if (!BestWindow)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Vault] Server Rejected - No Window Nearby")
		);
		return;
	}

	// 선택한 창문의 실제 넘기 가능 여부 검증과 실행은 창문 액터에 위임한다.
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

	// 요청이 성공한 시점부터 재사용 대기 시간을 계산한다.
	LastSuccessfulVaultTime = CurrentTime;

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Vault] Server Approved - %s"),
		*BestWindow->GetName()
	);
}

//------------------------[13] 아이템 / 상호작용------------------------

void ACatch_ItCharacter::OnUseItem()
{
	if (IsOutOfHealth() || IsVaulting())
	{
		return;
	}

	if (GetController() &&
		GetController()->IsMoveInputIgnored())
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[INPUT] Use Item - Left Ctrl")
	);

	// 컨트롤러의 시선 방향을 전달하여 인벤토리 컴포넌트에 아이템 사용을 요청한다.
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

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[INPUT] Interact - F Key Pressed")
	);

	UCIInteractionComponent* Interaction =
		FindComponentByClass<UCIInteractionComponent>();

	if (!Interaction)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Interaction] CIInteractionComponent Not Found")
		);
		return;
	}

	// 대상 탐색 및 상호작용 실행은 컴포넌트에 위임한다.
	Interaction->TryInteract();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Interaction] TryInteract Called")
	);
}

//------------------------[14] 가구 수색 애니메이션------------------------


void ACatch_ItCharacter::PlaySearchAnimationFromServer()
{
	if (!HasAuthority() || IsOutOfHealth())
	{
		return;
	}

	MulticastPlaySearchAnimation();
}

void ACatch_ItCharacter::MulticastPlaySearchAnimation_Implementation()
{
	// 전용 서버에서는 화면에 표시할 애니메이션을 실행하지 않는다.
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BP_PlaySearchAnimation();
}

//------------------------[15] 피격 애니메이션------------------------

void ACatch_ItCharacter::MulticastPlayHitAnimation_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BP_PlayHitAnimation();
}

//------------------------[16] 창문 넘기 애니메이션 및 소유 클라이언트 이동------------------------

void ACatch_ItCharacter::MulticastPlayVaultAnimation_Implementation(
	float Distance,
	float Height,
	float VaultYaw,
	float Duration)
{
	if (GetNetMode() == NM_DedicatedServer ||
		IsOutOfHealth())
	{
		return;
	}

	ApplyFacingYaw(VaultYaw);

	// 소유 클라이언트에도 서버가 승인한 Root Motion 이동을 적용한다.
	// 다른 캐릭터의 위치는 기존 이동 복제를 통해 전달된다.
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

	BP_PlayVaultAnimation();
}


//------------------------[17] 탈출구 상호작용 연출------------------------

void ACatch_ItCharacter::SetEscapeHoldAnimationFromServer(bool bStart)
{
	if (!HasAuthority())
	{
		return;
	}

	// 탈락 상태에서는 새 연출의 시작만 막고, 종료 요청은 허용한다.
	if (bStart && IsOutOfHealth())
	{
		return;
	}

	MulticastSetEscapeHoldAnimation(bStart);
}

void ACatch_ItCharacter::MulticastSetEscapeHoldAnimation_Implementation(
	bool bStart)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BP_SetEscapeHoldAnimation(bStart);
}


//------------------------[18] 창문 넘기 이동 및 착지 처리------------------------

bool ACatch_ItCharacter::IsVaulting() const
{
	const UCharacterMovementComponent* Movement =
		GetCharacterMovement();

	// 서버의 진행 플래그와 이동 모드를 함께 확인한다.
	return bVaultMoveInProgress ||
		(Movement && Movement->MovementMode == MOVE_Flying);
}

bool ACatch_ItCharacter::BeginVaultMovement(
	const FVector& Destination)
{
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

	// 착지 보정 및 실패 시 복귀에 사용할 위치를 저장한다.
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

	const float VaultYaw = Direction.Rotation().Yaw;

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

	// 이동 완료가 감지되지 않는 경우를 대비한 종료 시각이다.
	VaultMovementTimeout =
		GetWorld()->GetTimeSeconds()
		+ VaultMoveDuration + 0.75f;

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

	// 동일한 이동 소스가 있으면 새로 추가하지 않는다.
	if (Movement->GetRootMotionSource(CIVaultMotionName).IsValid())
	{
		return true;
	}

	Movement->StopMovementImmediately();
	ApplyFacingYaw(VaultYaw);

	// 기존 이동보다 우선하는 점프 형태의 Root Motion Source를 구성한다.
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

	// 이동 종료 시 잔여 속도가 남지 않도록 한다.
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

	// 높이 이동을 허용하고 이동 모드 변경 콜백에서 평면 제한을 해제한다.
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

	if (Movement->MovementMode == MOVE_Flying)
	{
		if (!bVaultPlaneSuspended)
		{
			// 창문 넘기 종료 후 복원할 평면 제한 설정을 저장한다.
			bSavedPlaneConstraint =
				Movement->bConstrainToPlane;

			Movement->SetPlaneConstraintEnabled(false);

			bVaultPlaneSuspended = true;
		}
	}
	else if (bVaultPlaneSuspended)
	{
		Movement->RemoveRootMotionSource(CIVaultMotionName);

		// 착지 실패로 낙하 중이면 평면 제한 복원을 미룬다.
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

	// 탈락, 이동 소스 제거, 정상 완료 또는 제한 시간 초과 시 종료한다.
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

	Movement->RemoveRootMotionSource(CIVaultMotionName);
	Movement->StopMovementImmediately();

	bool bLandingValid = false;

	const FVector CurrentLocation = GetActorLocation();

	// 점프 높이가 착지 거리 판정에 섞이지 않도록 수평 오차를 따로 계산한다.
	const float LandingDistanceSquared =
		FVector::DistSquared2D(
			CurrentLocation,
			VaultTargetLocation
		);

	// 출발점 쪽에 막힌 캐릭터가 반대편으로 보정되는 것을 방지한다.
	const bool bNearDestination =
		LandingDistanceSquared <
		FVector::DistSquared2D(
			CurrentLocation,
			VaultStartLocation
		);

	const bool bValidHeight =
		FMath::Abs(CurrentLocation.Z - VaultTargetLocation.Z)
		<= VaultJumpHeight + 25.0f;

	// 목표 쪽에 도달했고 높이 및 수평 오차가 허용 범위일 때만 착지를 보정한다.
	// TeleportTo의 충돌 검사를 유지하여 위치 이동의 성공 여부를 확인한다.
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

	// 착지 조건을 만족하지 못했거나 위치 보정에 실패하면 출발점 복귀를 시도한다.
	if (!bLandingValid)
	{
		bLandingValid = TeleportTo(
			VaultStartLocation,
			GetActorRotation(),
			false,
			false
		);
	}

	if (IsOutOfHealth())
	{
		Movement->DisableMovement();
	}
	else
	{
		// 착지와 복귀가 모두 실패하면 낙하 상태로 전환해 지면을 찾도록 한다.
		Movement->SetMovementMode(
			bLandingValid ? MOVE_Walking : MOVE_Falling
		);
	}

	ForceNetUpdate();
}
void ACatch_ItCharacter::MulticastPlayDamageSound_Implementation()
{
	UCIGameAudio::PlayHitAtLocation(this, GetActorLocation());
}
