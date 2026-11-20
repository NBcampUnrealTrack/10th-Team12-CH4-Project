#include "CIStatusEffectComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Movement/CICharacterMovementComponent.h"

UCIStatusEffectComponent::UCIStatusEffectComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UCIStatusEffectComponent::BeginPlay()
{
	Super::BeginPlay();

	// 효과가 없을 때의 기본 속도를 기록
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (const UCICharacterMovementComponent* Movement = Cast<UCICharacterMovementComponent>(Character->GetCharacterMovement()))
		{
			BaseUnassignedSpeed = Movement->UnassignedWalkSpeed;
			BasePoliceSpeed = Movement->PoliceWalkSpeed;
			BaseThiefSpeed = Movement->ThiefWalkSpeed;
		}
	}
}

void UCIStatusEffectComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 컴포넌트가 사라질 때 대기 중인 타이머도 정리
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BoostTimer);
		World->GetTimerManager().ClearTimer(SlowTimer);
		World->GetTimerManager().ClearTimer(TaserSelfStopTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UCIStatusEffectComponent::ApplySpeedBoost(float Multiplier, float Duration)
{
	// 서버에서만, 시간이 0보다 클 때만
	if (!GetOwner() || !GetOwner()->HasAuthority() || Duration <= 0.f)
	{
		return;
	}

	BoostMultiplier = FMath::Max(0.f, Multiplier);

	// 이미 걸려 있으면 타이머를 새로 걸어서 시간을 갱신
	GetWorld()->GetTimerManager().SetTimer(BoostTimer, this, &UCIStatusEffectComponent::EndBoost, Duration, false);
	RefreshSpeed();
}

void UCIStatusEffectComponent::ApplySpeedSlow(float Multiplier, float Duration)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Duration <= 0.f)
	{
		return;
	}

	SlowMultiplier = FMath::Max(0.f, Multiplier);

	GetWorld()->GetTimerManager().SetTimer(SlowTimer, this, &UCIStatusEffectComponent::EndSlow, Duration, false);
	RefreshSpeed();
}

void UCIStatusEffectComponent::EndBoost()
{
	BoostMultiplier = 1.f;
	RefreshSpeed();
}

void UCIStatusEffectComponent::EndSlow()
{
	SlowMultiplier = 1.f;
	RefreshSpeed();
}

void UCIStatusEffectComponent::RefreshSpeed()
{
	// 최종 배율
	SpeedMultiplier = BoostMultiplier * SlowMultiplier * TaserSelfStopMultiplier;

	// RepNotify 직접 호출
	OnRep_SpeedMultiplier();
}

void UCIStatusEffectComponent::OnRep_SpeedMultiplier()
{
	ApplySpeedToMovement();
}

void UCIStatusEffectComponent::ApplySpeedToMovement()
{


	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCICharacterMovementComponent* Movement = Character ? Cast<UCICharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	if (!Movement)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Status] %s has no CICharacterMovementComponent"), *GetNameSafe(GetOwner()));
		return;
	}

	Movement->UnassignedWalkSpeed = BaseUnassignedSpeed * SpeedMultiplier;
	Movement->PoliceWalkSpeed = BasePoliceSpeed * SpeedMultiplier;
	Movement->ThiefWalkSpeed = BaseThiefSpeed * SpeedMultiplier;

	UE_LOG(LogTemp, Log, TEXT("[Status][%s] %s speed x%.2f -> MaxSpeed %.0f"),
		GetNetMode() == NM_DedicatedServer ? TEXT("Server") : (GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Host")),
		*GetNameSafe(GetOwner()), SpeedMultiplier, Movement->GetMaxSpeed());
}

void UCIStatusEffectComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// 이동 속도는 서버와 본인 클라이언트만 알면 됨
	DOREPLIFETIME_CONDITION(UCIStatusEffectComponent, SpeedMultiplier, COND_OwnerOnly);
}

void UCIStatusEffectComponent::ApplyTaserSelfStop(float Duration)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Duration <= 0.f)
	{
		return;
	}

	TaserSelfStopMultiplier = 0.f;

	GetWorld()->GetTimerManager().SetTimer(
		TaserSelfStopTimer,
		this,
		&UCIStatusEffectComponent::EndTaserSelfStop,
		Duration,
		false
	);

	RefreshSpeed();
}

void UCIStatusEffectComponent::EndTaserSelfStop()
{
	TaserSelfStopMultiplier = 1.f;
	RefreshSpeed();
}
