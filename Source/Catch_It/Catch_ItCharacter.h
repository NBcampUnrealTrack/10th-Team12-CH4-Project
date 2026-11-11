// Copyright Epic Games, Inc. All Rights Reserved.
// 혼잣말이 조금 많을 수도 있음
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameMode/CITypes.h"
#include "Catch_ItCharacter.generated.h"


// 필요한 타입만 미리 선언하고
class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class ACIPlayerState;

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
	// 탑 다운 카메라 제작하기
	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = "Components",
		meta = (AllowPrivateAccess = "true")
	)
	UCameraComponent* TopDownCameraComponent;

	// 캐릭터와 카메라 사이의 거리 유지하기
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

	// 경찰 전용 공격 입력
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* AttackAction;

	// 도둑 전용 창문 넘기 입력
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* VaultAction;

	// 경찰 / 도둑 공통 아이템 사용
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* UseItemAction;

	// [신규] 경찰 / 도둑 공통 상호작용
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* InteractAction;

	// 서버가 가지고 있는 캐릭터의 현재 바라보는 방향.
	UPROPERTY(ReplicatedUsing = OnRep_FacingYaw)
	float ReplicatedFacingYaw = 0.0f;
	// 서버로 마우스 방향을 전송하는 시간 간격.
	UPROPERTY(EditDefaultsOnly, Category = "Network|Facing")
	float FacingSyncInterval = 0.05f;
	// 마지막 서버 전송 이후 지난 시간
	float FacingSyncElapsedTime = 0.0f;
	// 마지막으로 서버에 전달한 Yaw 값
	float LastSentFacingYaw = 0.0f;
	// 이 각도 이상 차이날 때만 서버에 전달
	UPROPERTY(EditDefaultsOnly, Category = "Network|Facing")
	float FacingSyncMinAngle = 0.5f;

	// 현재 Character와 CIPlayerState를 연결한다.
	void InitializePlayerRole();
	// PlayerState에서 최종 역할이 변경되었을 때 호출된다.
	UFUNCTION()
	void HandlePlayerRoleChanged(ECIPlayerRole NewRole);

public:

	ACatch_ItCharacter(
		const FObjectInitializer& ObjectInitializer
	);

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	virtual void PossessedBy(AController* NewController) override;
	// PlayerState가 서버에서 복제되어 Character에 연결되었을 때 호출된다.
	virtual void OnRep_PlayerState() override;
	// Character가 입력을 받을 때 인풋액션에 연결
	virtual void SetupPlayerInputComponent(
		class UInputComponent* PlayerInputComponent
	) override;

	// ReplicatedFacingYaw를 다른 Client에게 전달하기 위해 필요하다.
	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;
	// Character에서는 기능 분기를 편하게 하기 위해 캐싱(?)해서 사용한다.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Player Role")
	ECIPlayerRole CurrentPlayerRole = ECIPlayerRole::None;


protected:
	// IA_Move 입력을 받아 WASD 이동을 처리하시고요
	void Move(const FInputActionValue& Value);
	// 마우스 커서가 가리키는 월드 위치를 기준으로 캐릭터가 바라보는 방향을 계산하고 회전시킨다.
	void UpdateMouseFacing(float DeltaSeconds);
	// Client / Server / 다른 Client 모두같은 회전 적용 코드를 사용하기 위해 함수로 분리한다.
	void ApplyFacingYaw(float NewFacingYaw);
	// Client에서 계산한 캐릭터의 바라보는 방향을 Dedicated Server로 전달한다.
	UFUNCTION(Server, Unreliable)
	void ServerSetFacingYaw(float NewFacingYaw);
	// 다른 플레이어 캐릭터의 방향을 내 화면에 적용하는 데 사용한다.
	UFUNCTION()
	void OnRep_FacingYaw();

	void OnAttack();

	// Spacebar 입력을 처리한다.
	void OnVault();
	// 클라이언트가 창문 넘기를 요청한다.
	// 서버에서 실제 역할, 거리, 착지 가능 여부를 확인한다.
	UFUNCTION(Server, Reliable)
	void ServerTryVault();

	// 창문 넘기 성공 후 연속 실행을 제한하는 시간 (초)
	UPROPERTY(EditDefaultsOnly, Category = "Vault",
		meta = (ClampMin = "0.0"))
	float VaultCooldownSeconds = 0.4f;

	// 서버에서 마지막으로 창문 넘기에 성공한 시간
	float LastSuccessfulVaultTime = -1000.0f;

	void OnUseItem();
	void OnInteract();

public:
	FORCEINLINE UCameraComponent* GetTopDownCameraComponent() const
	{
		return TopDownCameraComponent;
	}

	FORCEINLINE USpringArmComponent* GetCameraBoom() const
	{
		return CameraBoom;
	}

protected:

	// 경찰 공격에 관한 내용
	// 클라이언트에서 서버로 공격 요청
	UFUNCTION(Server, Reliable)
	void ServerTryAttack();

	// 서버에서 승인한 공격 동작을 모든 관련 클라이언트에 전달
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayPoliceAttack();

	// 공격 애니메이션 또는 이펙트를 Blueprint에서 연결하기 위한 이벤트
	UFUNCTION(BlueprintImplementableEvent, Category = "Police|Attack")
	void BP_PlayPoliceAttackVisual();


	// 공격이 뻗어나가는 거리 (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
		meta = (ClampMin = "10.0"))
	float PoliceAttackDistance = 120.0f;

	// 공격 판정 구체의 반경 (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
		meta = (ClampMin = "1.0"))
	float PoliceAttackRadius = 30.0f;

	// 공격 간 최소 시간 간격 (초)
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
		meta = (ClampMin = "0.0"))
	float PoliceAttackCooldown = 0.25f;

	// 마지막 공격 시간 (서버에서 관리)
	float LastPoliceAttackTime = -1000.0f;
};