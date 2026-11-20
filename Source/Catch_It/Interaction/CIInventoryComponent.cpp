#include "CIInventoryComponent.h"
#include "UI/CITaserBeamEffect.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Actor.h"
#include "CIFurniture.h"
#include "CIInteractionComponent.h"
#include "State/CIPlayerState.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameMode/CIGameModeBase.h"
#include "CIStatusEffectComponent.h"
#include "State/CIGameStateBase.h"
#include "Engine/OverlapResult.h"
#include "Catch_ItCharacter.h"
#include "CITrap.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "State/CIGameStateBase.h"

// 로그에 누가 출력했는지(서버/클라이언트)를 함께 찍어줌
static const TCHAR* GetNetRoleText(const UActorComponent* Comp)
{
	switch (Comp->GetNetMode())
	{
	case NM_DedicatedServer: return TEXT("Server");
	case NM_Client:          return TEXT("Client");
	default:                 return TEXT("Host/Standalone");
	}
}

UCIInventoryComponent::UCIInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UCIInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 컴포넌트가 사라질 때 대기 중인 타이머도 정리
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReplaceTimer);
		World->GetTimerManager().ClearTimer(ReplacementRangeTimer);
        World->GetTimerManager().ClearTimer(DetectorTrackingTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool UCIInventoryComponent::IsItemAllowedForOwner(EItemType Item) const
{
	if (!IsValidCIItemType(Item) || Item == EItemType::None) return false;
	const EItemOwnerRole Allowed = GetItemOwnerRole(Item);
	if (Allowed == EItemOwnerRole::Both || bIgnoreRoleForTest)
	{
		return true;
	}

	// 캐릭터의 PlayerState에서 최종 역할을 읽음
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const ACIPlayerState* PS = Pawn ? Pawn->GetPlayerState<ACIPlayerState>() : nullptr;
	if (!PS)
	{
		return false;   // 역할을 모르면 역할이 지정된 아이템은 줄 수 없음
	}

	return (Allowed == EItemOwnerRole::Police && PS->PlayerRole == ECIPlayerRole::Police)
		|| (Allowed == EItemOwnerRole::Thief && PS->PlayerRole == ECIPlayerRole::Thief);
}

void UCIInventoryComponent::SetCurrentItem(EItemType NewItem)
{
	// 유효하지 않은 저장값이 들어와도 빈 슬롯으로 정리함
	CurrentItem = IsValidCIItemType(NewItem) ? NewItem : EItemType::None;
	// 서버에서는 RepNotify가 자동 호출되지 않으므로 직접 호출
	OnRep_CurrentItem();
}

EAcquireResult UCIInventoryComponent::TryAcquireItem(EItemType NewItem, AActor* Source)
{
	const AActor* Owner = GetOwner();

	if (!Owner || !Owner->HasAuthority())
	{
		return EAcquireResult::Rejected;
	}

	// None이거나 현재 enum에 등록되지 않은 값이면 거부
	const UEnum* ItemEnum = StaticEnum<EItemType>();

	if (!IsValidCIItemType(NewItem) || NewItem == EItemType::None ||
		!ItemEnum ||
		!ItemEnum->IsValidEnumValue(static_cast<int64>(NewItem)))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Inventory] Invalid item value received: %d"),
			static_cast<int32>(NewItem));

		return EAcquireResult::Rejected;
	}

	// 추격 중이 아니면 아이템 획득 불가
	if (!CanUseItemNow())
	{
		UE_LOG(LogTemp, Log,
			TEXT("[Inventory][%s] acquire blocked: not in chasing phase"),
			GetNetRoleText(this));

		return EAcquireResult::Rejected;
	}

	// 이 역할이 가질 수 없는 아이템이면 거절. 가구에 아이템이 남음
	if (!IsItemAllowedForOwner(NewItem))
	{
		return EAcquireResult::WrongRole;
	}

	// 열쇠는 슬롯 X 개수만
	if (NewItem == EItemType::Key)
	{
		// 추격 중이 아니면 열쇠 획득 불가. 가구에 열쇠 남음
		if (!IsKeyCollectionAllowed())
		{
			UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] key blocked: not in chasing phase"), GetNetRoleText(this));
			return EAcquireResult::Rejected;
		}

		AddKey(1);
		return EAcquireResult::KeyAdded;
	}

	// 교체 질문의 답을 아직 못 받았으면 새 아이템은 받지 X
	if (PendingItem != EItemType::None)
	{
		return EAcquireResult::Rejected;
	}

	// 같은 아이템을 이미 들고 있으면 교체도 습득도 불가. 주인에게만 알림
	if (CurrentItem == NewItem)
	{
		ClientNotifyAlreadyHave(NewItem);
		return EAcquireResult::AlreadyHave;
	}

	// 슬롯이 비어 있을시 자동 장착
	if (CurrentItem == EItemType::None)
	{
		SetCurrentItem(NewItem);
		return EAcquireResult::Equipped;
	}

	// 슬롯이 차 있으면 교체 답을 기다림. 아이템이 나온 가구도 함께 기억
	PendingItem = NewItem;
	PendingSource = Source;
	bReplacementHasSource = IsValid(Source);
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace pending: %s -> %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(CurrentItem), *UEnum::GetValueAsString(NewItem));

	// 주인 클라이언트에 교체 질문을 띄우라고 알림
	ClientRequestReplace(NewItem, CurrentItem, Source);

	// 가구 앞에서는 F를 누르거나 떠날 때까지 기다림. 출처 없는 디버그 지급만 기존 제한 시간을 씀
	if (bReplacementHasSource)
	{
		GetWorld()->GetTimerManager().SetTimer(ReplacementRangeTimer, this,
			&UCIInventoryComponent::CheckReplacementRange, .1f, true);
	}
	else if (ReplaceTimeout > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(
			ReplaceTimer, this, &UCIInventoryComponent::OnReplaceTimeout, ReplaceTimeout, false);
	}

	return EAcquireResult::AwaitingReplace;
}

void UCIInventoryComponent::AddKey(int32 Amount)
{
	// 0보다 큰 수일 때만 증가(서버)
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Amount <= 0)
	{
		return;
	}

	KeyCount += Amount;
	OnRep_KeyCount();

	// 게임모드에 열쇠 획득을 알림. 열쇠 하나당 한 번씩 호출 (서버. 로비 등 다른 게임모드에서는 nullptr)
	if (ACIGameModeBase* GM = GetWorld()->GetAuthGameMode<ACIGameModeBase>())
	{
		for (int32 i = 0; i < Amount; ++i)
		{
			GM->ReportKeyCollected();
		}
	}
}

bool UCIInventoryComponent::IsKeyCollectionAllowed() const
{
	// 추격 중일 때만 열쇠 획득 가능
	const ACIGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;
	if (!GS || GS->Phase != ECIMatchPhase::Chasing)
	{
		return false;
	}

	// 열쇠는 도둑만 획득 가능
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const ACIPlayerState* PS = OwnerPawn ? OwnerPawn->GetPlayerState<ACIPlayerState>() : nullptr;
	return PS && PS->PlayerRole == ECIPlayerRole::Thief;
}

void UCIInventoryComponent::ClientRequestReplace_Implementation(EItemType NewItem, EItemType OldItem, AActor* Source)
{
	// 키 입력은 그대로 두고 HUD에 교체할 아이템만 알려줌
	bAwaitingReplacement = true;
	LocalReplacementSource = Source;
	LocalReplacementItem = NewItem;
	OnReplaceRequested.Broadcast(NewItem, OldItem);

	// 테스트로그
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace requested: %s -> %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(OldItem), *UEnum::GetValueAsString(NewItem));
}

void UCIInventoryComponent::ClientCancelReplace_Implementation()
{
	// 교체 완료나 취소를 받으면 F 안내도 지움
	bAwaitingReplacement = false;
	LocalReplacementSource.Reset();
	LocalReplacementItem = EItemType::None;
	OnReplaceCancelled.Broadcast();

	// 테스트 로그
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace prompt cleared"), GetNetRoleText(this));
}

void UCIInventoryComponent::OnReplaceTimeout()
{
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace timed out -> declined"), GetNetRoleText(this));

	// 플레이어 화면의 팝업을 닫도록 알리고, 거절로 처리 (가구 잠금도 이때 풀림)
	ServerRespondReplace_Implementation(false);
}

bool UCIInventoryComponent::IsReplacementSourceInRange() const
{
	if (!bReplacementHasSource) return true;
	const AActor* Owner = GetOwner();
	const UCIInteractionComponent* Interaction = Owner ? Owner->FindComponentByClass<UCIInteractionComponent>() : nullptr;
	return Interaction && Interaction->IsActorInInteractRange(PendingSource.Get());
}

void UCIInventoryComponent::CheckReplacementRange()
{
	if (PendingItem != EItemType::None && !IsReplacementSourceInRange())
	{
		ServerRespondReplace_Implementation(false);
	}
}

void UCIInventoryComponent::ServerRespondReplace_Implementation(bool bAccept)
{
	// 대기 중인 질문이 없으면 무시(서버)
	if (PendingItem == EItemType::None)
	{
		UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] respond ignored: nothing pending"), GetNetRoleText(this));
		return;
	}

	// 시간 제한 타이머 정리
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReplaceTimer);
		World->GetTimerManager().ClearTimer(ReplacementRangeTimer);
	}
	// 멀어진 뒤 늦게 도착한 F 요청으로 아이템을 얻지 못하게 서버에서도 다시 확인함
	bAccept = bAccept && IsReplacementSourceInRange() && IsItemAllowedForOwner(PendingItem);

	// 임시 보관 중이던 아이템과 출처 가구를 꺼내고 대기 상태 해제
	const EItemType NewItem = PendingItem;
	AActor* Source = PendingSource.Get();

	// 교체로 내놓게 되는 아이템. 질문 중에 아이템을 사용했다면 None
	const EItemType ReplacedItem = CurrentItem;

	PendingItem = EItemType::None;
	PendingSource.Reset();

	// 수락 시 기존 아이템을 새 아이템으로 교체
	if (bAccept)
	{
		SetCurrentItem(NewItem);
	}

	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] replace %s (new item: %s)"),
		GetNetRoleText(this), bAccept ? TEXT("ACCEPTED") : TEXT("DECLINED"), *UEnum::GetValueAsString(NewItem));

	// 결과를 가구에 알림. 수락이면 가구는 수색 완료, 거절이면 아이템이 남음
	if (ACIFurniture* Furniture = Cast<ACIFurniture>(Source))
	{
		Furniture->OnItemResolved(GetOwner(), bAccept, bAccept ? ReplacedItem : EItemType::None);
	}
	ClientCancelReplace();
}

void UCIInventoryComponent::ServerUseItem_Implementation(FVector_NetQuantizeNormal AimDirection)
{

	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] ServerUseItem received, current = %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(CurrentItem));

	// 사용할 아이템이 없으면 무시
	if (CurrentItem == EItemType::None)
	{
		return;
	}

	// 사용할 아이템을 기억해 두고 슬롯을 비움
	const EItemType Used = CurrentItem;
	SetCurrentItem(EItemType::None);

	// 조준 방향 정리. 길이를 1로 맞추고, 방향이 없으면 캐릭터의 앞쪽 방향을 사용
	FVector Dir = AimDirection.GetSafeNormal();
	if (Dir.IsNearlyZero() && GetOwner())
	{
		Dir = GetOwner()->GetActorForwardVector();
	}

	// 아이템 효과 적용
	ApplyItemEffect(Used, Dir);

	//테스트용 로그
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] used %s, dir = %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(Used), *Dir.ToString());
}

void UCIInventoryComponent::ServerDebugGiveItem_Implementation(EItemType Item)
{
	// 요청한 아이템을 바로 획득 처리
	// 테스트용 로그
	const EAcquireResult Result = TryAcquireItem(Item);
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] debug give %s -> %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(Item), *UEnum::GetValueAsString(Result));
}

void UCIInventoryComponent::OnRep_CurrentItem()
{
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] %s item = %s"),
		GetNetRoleText(this), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(CurrentItem));

	// HUD 아이템 칸 갱신용 이벤트
	OnItemChanged.Broadcast(CurrentItem);
}

void UCIInventoryComponent::OnRep_KeyCount()
{
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] %s keys = %d"),
		GetNetRoleText(this), *GetNameSafe(GetOwner()), KeyCount);

	// HUD 열쇠 표시 갱신용 이벤트
	OnKeyCountChanged.Broadcast(KeyCount);
}

void UCIInventoryComponent::ClientNotifyAlreadyHave_Implementation(EItemType Item)
{
	// 이 컴포넌트 주인의 클라이언트에서 실행됨. UI가 이 델리게이트를 받아 메시지를 띄움
	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] already have %s"),
		GetNetRoleText(this), *UEnum::GetValueAsString(Item));
	OnAlreadyHave.Broadcast(Item);
}

void UCIInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// 본인에게만 복제
	DOREPLIFETIME_CONDITION(UCIInventoryComponent, CurrentItem, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UCIInventoryComponent, KeyCount, COND_OwnerOnly);
}

void UCIInventoryComponent::ApplyItemEffect(EItemType Item, const FVector& AimDir)
{
	AActor* Owner = GetOwner();
	UCIStatusEffectComponent* Effects = Owner ? Owner->FindComponentByClass<UCIStatusEffectComponent>() : nullptr;

	switch (Item)
	{
	case EItemType::EnergyDrink:
		if (Effects)
		{
			Effects->ApplySpeedBoost(EnergyDrinkSpeedMultiplier, EnergyDrinkDuration);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Inventory] %s has no CIStatusEffectComponent"), *GetNameSafe(Owner));
		}
		break;

	case EItemType::Taser:
		UseTaser();
		break;

	case EItemType::Detector:      
		UseDetector();
		break;

	case EItemType::Trap:
		UseTrap();
		break;

	default:
		UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] effect not implemented: %s"),
			GetNetRoleText(this), *UEnum::GetValueAsString(Item));
		break;
	}
}

bool UCIInventoryComponent::IsThiefTarget(const APawn* Pawn) const
{
	if (!Pawn)
	{
		return false;
	}
	if (bIgnoreRoleForTest)
	{
		return true;
	}

	const ACIPlayerState* PS = Pawn->GetPlayerState<ACIPlayerState>();
	return PS && PS->PlayerRole == ECIPlayerRole::Thief;
}


void UCIInventoryComponent::UseTaser()
{
	APawn* OwnerPawn = Cast<APawn>(GetOwner());

	if (!OwnerPawn || !GetWorld())
	{
		return;
	}

	// 테이저 발사자 자신도 1초간 정지
	if (UCIStatusEffectComponent* SelfEffects =
		OwnerPawn->FindComponentByClass<UCIStatusEffectComponent>())
	{
		SelfEffects->ApplyTaserSelfStop(1.f);
	}

	// 캐릭터가 실제로 바라보는 방향
	const FVector Direction = OwnerPawn->GetActorForwardVector().GetSafeNormal2D();

	const FVector Origin =
		OwnerPawn->GetActorLocation() + FVector(0.f, 0.f, 60.f);

	const FVector End = Origin + Direction * TaserRange;

	FCollisionQueryParams Params(
		SCENE_QUERY_STAT(TaserTrace),
		false,
		OwnerPawn
	);

	UE_LOG(LogTemp, Warning,
		TEXT("[Taser] Direction = %s"),
		*Direction.ToString());

	FHitResult Hit;

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		Origin,
		End,
		ECC_Pawn,
		Params
	);

	const FVector DebugEnd = bHit ? Hit.Location : End;

	// 디버그 선 대신 실제 판정 끝점을 복제해서 양쪽 화면에 전기 연출을 띄움
	ACITaserBeamEffect::SpawnBeam(this, Origin, DebugEnd, bHit);

	if (!bHit)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Taser] MISS"));
		return;
	}

	AActor* HitActor = Hit.GetActor();

	// 도둑인지 확인
	APawn* HitPawn = Cast<APawn>(HitActor);

	if (!HitPawn || !IsThiefTarget(HitPawn))
	{
		UE_LOG(LogTemp, Log,
			TEXT("[Taser] HIT but not thief: %s"),
			*GetNameSafe(HitActor));

		return;
	}

	// 상태이상 컴포넌트 확인
	UCIStatusEffectComponent* Effects =
		HitPawn->FindComponentByClass<UCIStatusEffectComponent>();

	if (!Effects)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Taser] %s has no CIStatusEffectComponent"),
			*GetNameSafe(HitPawn));

		return;
	}

	// 테이저 효과 적용
	Effects->ApplySpeedSlow(
		TaserSlowMultiplier,
		TaserSlowDuration
	);

	UE_LOG(LogTemp, Log,
		TEXT("[Taser] SUCCESS - Hit thief: %s"),
		*GetNameSafe(HitPawn));
}

void UCIInventoryComponent::UseDetector()
{
    StopDetectorTracking();
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!OwnerPawn || !GameState)
	{
		return;
	}

	// 숨지 않은 도둑 중 가장 가까운 한 명을 고름
	const FVector Origin = OwnerPawn->GetActorLocation();
	APawn* NearestThief = nullptr;
	double NearestDistSq = TNumericLimits<double>::Max();

	for (APlayerState* PS : GameState->PlayerArray)
	{
		APawn* Pawn = PS ? PS->GetPawn() : nullptr;
		if (!Pawn || Pawn == OwnerPawn || !IsThiefTarget(Pawn))
		{
			continue;
		}

		// 죽은 도둑은 제외
		const ACatch_ItCharacter* Character = Cast<ACatch_ItCharacter>(Pawn);
		if (Character && Character->IsOutOfHealth())
		{
			continue;
		}

		// 가구에 숨은 도둑은 제외
		if (Pawn->IsHidden())
		{
			continue;
		}

		const double DistSq = FVector::DistSquared2D(Origin, Pawn->GetActorLocation());
		if (DistSq < NearestDistSq)
		{
			NearestDistSq = DistSq;
			NearestThief = Pawn;
		}
	}

	if (!NearestThief || !FMath::IsFinite(DetectorDisplayDuration) || DetectorDisplayDuration <= 0.f)
	{
		UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] detector: no visible thief"), GetNetRoleText(this));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Inventory][%s] detector nearest = %s (dist %.0f)"),
		GetNetRoleText(this), *GetNameSafe(NearestThief), FMath::Sqrt(NearestDistSq));

	// 시작할 때만 파동을 켜고, 이후에는 같은 도둑의 좌표만 갱신함
	TArray<FVector> Targets;
	Targets.Add(NearestThief->GetActorLocation());
    DetectorTrackedPawn = NearestThief;
    DetectorTrackingEndsAt = GetWorld()->GetTimeSeconds() + DetectorDisplayDuration;
    ClientShowDirections(Targets, DetectorDisplayDuration);
    GetWorld()->GetTimerManager().SetTimer(DetectorTrackingTimer, this,
        &ThisClass::UpdateDetectorTracking, .1f, true);
}

void UCIInventoryComponent::ClientShowDirections_Implementation(const TArray<FVector>& TargetLocations, float Duration)
{
	// 이 컴포넌트 주인의 클라이언트에서 실행됨
	const AActor* Owner = GetOwner();
	for (const FVector& Target : TargetLocations)
	{
		// 구독
		OnDirectionShown.Broadcast(Target, Duration);

#if ENABLE_DRAW_DEBUG
		// 사용한 경찰 위치에서 도둑 위치로 선을 그림
		if (bDrawDebugDirections && Owner && GetWorld())
		{
			DrawDebugLine(GetWorld(), Owner->GetActorLocation(), Target, FColor::Red, false, Duration, 0, 3.f);
		}
#endif
	}
}

void UCIInventoryComponent::UseTrap()
{
	// 서버에서 실행되는 함수
	AActor* Owner = GetOwner();
	APawn* OwnerPawn = Cast<APawn>(Owner);

	if (!Owner || !Owner->HasAuthority() || !OwnerPawn || !GetWorld())
	{
		return;
	}

	// 덫 클래스가 지정되어 있는지 확인
	if (!TrapClass)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Trap] TrapClass is not assigned"));
		return;
	}

	// 설치를 한 플레이어의 역할 확인
	ACIPlayerState* PS =
		OwnerPawn->GetPlayerState<ACIPlayerState>();

	if (!PS)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Trap] PlayerState is nullptr"));
		return;
	}

	const ECIPlayerRole OwnerRole = PS->PlayerRole;

	if (!bIgnoreRoleForTest &&
		OwnerRole != ECIPlayerRole::Police &&
		OwnerRole != ECIPlayerRole::Thief)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Trap] Invalid placer role: %s"),
			*UEnum::GetValueAsString(OwnerRole));
		return;
	}

	// 캐릭터 발밑 위치 계산
	FVector SpawnLocation = OwnerPawn->GetActorLocation();

	if (const ACharacter* Character = Cast<ACharacter>(OwnerPawn))
	{
		if (const UCapsuleComponent* Capsule =
			Character->GetCapsuleComponent())
		{
			SpawnLocation.Z -= Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	// 원기둥 메시가 바닥에 묻히지 않도록
	SpawnLocation.Z += 3.f;

	const FTransform SpawnTransform(
		FRotator::ZeroRotator,
		SpawnLocation
	);

	// 설치한 플레이어 정보가 BeginPlay보다 먼저 설정되도록 지연 생성
	ACITrap* Trap = GetWorld()->SpawnActorDeferred<ACITrap>(
		TrapClass,
		SpawnTransform,
		Owner,
		OwnerPawn,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn
	);

	if (!Trap)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Trap] Failed to spawn trap"));
		return;
	}

	// 설치한 플레이어와 역할 전달
	Trap->InitTrap(
		OwnerPawn,
		OwnerRole,
		bIgnoreRoleForTest
	);

	UGameplayStatics::FinishSpawningActor(
		Trap,
		SpawnTransform
	);

	UE_LOG(LogTemp, Log,
		TEXT("[Trap] %s placed trap at %s"),
		*GetNameSafe(OwnerPawn),
		*SpawnLocation.ToString());
}

bool UCIInventoryComponent::CanUseItemNow() const
{
	const ACIGameStateBase* GS =
		GetWorld() ? GetWorld()->GetGameState<ACIGameStateBase>() : nullptr;

	return GS && GS->Phase == ECIMatchPhase::Chasing;
}
void UCIInventoryComponent::UpdateDetectorTracking()
{
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    const APawn* Target = DetectorTrackedPawn.Get();
    const ACatch_ItCharacter* TargetCharacter = Cast<ACatch_ItCharacter>(Target);
    const ACatch_ItCharacter* OwnerCharacter = Cast<ACatch_ItCharacter>(OwnerPawn);
    // 숨은 도둑은 기존처럼 탐지하지 않음. 대상 소멸/체포/경기 종료 때도 지난 방향을 지움
    if (!OwnerPawn || !OwnerPawn->HasAuthority() || !GetWorld() || !CanUseItemNow() ||
        GetWorld()->GetTimeSeconds() >= DetectorTrackingEndsAt || !IsValid(Target) ||
        !IsThiefTarget(Target) || Target->IsHidden() ||
        (TargetCharacter && TargetCharacter->IsOutOfHealth()) || (OwnerCharacter && OwnerCharacter->IsOutOfHealth()))
    {
        StopDetectorTracking();
        return;
    }
    ClientUpdateDetectorLocation(Target->GetActorLocation(), true);
}

void UCIInventoryComponent::StopDetectorTracking()
{
    const bool bWasTracking = DetectorTrackingEndsAt > 0.0;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(DetectorTrackingTimer);
    DetectorTrackedPawn.Reset();
    DetectorTrackingEndsAt = 0.0;
    if (bWasTracking && GetOwner() && GetOwner()->HasAuthority()) ClientUpdateDetectorLocation(FVector::ZeroVector, false);
}

void UCIInventoryComponent::ClientUpdateDetectorLocation_Implementation(FVector_NetQuantize TargetLocation, bool bTracking)
{
    // 사용한 경찰의 HUD에만 전달함. 아이템 사용음과 파동 시작 이벤트는 다시 호출하지 않음
    OnDetectorLocationUpdated.Broadcast(TargetLocation, bTracking);
}
