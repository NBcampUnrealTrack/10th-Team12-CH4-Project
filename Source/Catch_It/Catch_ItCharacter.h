// Copyright Epic Games, Inc. All Rights Reserved.

/**
CTRL + F를 사용하면 편함

생성자 및 엔진 기본 함수
상호작용 연출          플레이어 시야 데이터 및 갱신
플레이어 역할          Enhanced Input
플레이어 체력          WASD 이동
카메라 접근            마우스 방향 회전 / 네트워크 동기화
창문 넘기             플레이어 역할 및 외형
카메라 컴포넌트        체력 동기화 및 탈락 처리
플레이어 시야 설정     경찰 근접 공격
상호작용 애니메이션    피격 애니메이션
창문 넘기            아이템 / 상호작용**/

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameMode/CITypes.h"
#include "Catch_ItCharacter.generated.h"

// 전방 선언
class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class ACIPlayerState;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UCanvas;
class UCanvasRenderTarget2D;

struct FInputActionValue;


// 체력 변경 이벤트
// 체력이 변경되었을 때 HUD에 현재 체력과 최대 체력을 전달한다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnCharacterHealthChanged,
    int32, NewHealth,
    int32, InMaxHealth
);

UCLASS(abstract)
class ACatch_ItCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    //------------------------생성자 및 엔진 기본 함수------------------------

    ACatch_ItCharacter(
        const FObjectInitializer& ObjectInitializer
    );

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    virtual void PossessedBy(AController* NewController) override;

    // PlayerState가 서버에서 복제되어 Character에 연결되었을 때 호출된다.
    virtual void OnRep_PlayerState() override;

    // 캐릭터가 입력을 입력 액션(인풋액션)에 연결한다.
    virtual void SetupPlayerInputComponent(
        class UInputComponent* PlayerInputComponent
    ) override;

    // 클라이언트에 복제할 속성을 등록한다.
    virtual void GetLifetimeReplicatedProps(
        TArray<FLifetimeProperty>& OutLifetimeProps
    ) const override;

    //------------------------상호작용 연출------------------------

    // F키를 놓았을 때 진행 중인 탈출 상호작용을 취소한다.
    void StopInteract();

    // 서버가 승인한 탈출구 상호작용 연출을 시작하거나 종료한다.
    void SetEscapeHoldAnimationFromServer(bool bStart);

    // 서버가 승인한 가구 수색 애니메이션을 시작한다.
    void PlaySearchAnimationFromServer();

    // 경찰의 공격 상태에 따른 이동속도 배율을 반환한다.
    UFUNCTION(BlueprintPure, Category = "Police|Attack")
    float GetPoliceAttackMovementMultiplier() const;

    //------------------------플레이어 역할------------------------

    // 현재 플레이어 역할을 캐싱한다.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Player Role")
    ECIPlayerRole CurrentPlayerRole = ECIPlayerRole::None;
    
    //------------------------플레이어 체력------------------------

    // 캐릭터 최대 체력
    // 현재 HUD의 하트가 2개이므로 기본값을 2로 설정한다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Health",
        meta = (ClampMin = "1"))
    int32 MaxHealth = 2;

    // 현재 체력
    // 서버에서 변경된 값을 클라이언트에 복제한다.
    UPROPERTY(ReplicatedUsing = OnRep_CurrentHealth,
        VisibleInstanceOnly, BlueprintReadOnly, Category = "Health")
    int32 CurrentHealth = 2;

    // 체력이 변경되면 HUD에 알리는 이벤트
    // Widget Blueprint에서 바인딩하여 하트 UI를 갱신한다.
    UPROPERTY(BlueprintAssignable, Category = "Health")
    FOnCharacterHealthChanged OnHealthChanged;

    // 서버에서 캐릭터의 체력을 감소시킨다.
    // 실제 서버 권한 검사는 구현부(CPP)에서 처리한다.
    UFUNCTION(BlueprintCallable, Category = "Health")
    void ApplyHealthDamage(int32 DamageAmount);

    // 현재 체력이 0인지 확인한다.
    UFUNCTION(BlueprintPure, Category = "Health")
    bool IsOutOfHealth() const;

    //------------------------카메라 접근------------------------

    FORCEINLINE UCameraComponent* GetTopDownCameraComponent() const
    {
        return TopDownCameraComponent;
    }

    FORCEINLINE USpringArmComponent* GetCameraBoom() const
    {
        return CameraBoom;
    }

    //------------------------창문 넘기------------------------

    // 서버에서 창문 넘기 이동을 시작한다.
    bool BeginVaultMovement(const FVector& Destination);

    // 현재 창문을 넘고 있는지 확인한다.
    UFUNCTION(BlueprintPure, Category = "Vault")
    bool IsVaulting() const;

    virtual void OnMovementModeChanged(
        EMovementMode PrevMovementMode,
        uint8 PreviousCustomMode
    ) override;

private:
    //------------------------카메라 컴포넌트------------------------
    
    // 탑 뷰 카메라 
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Components",
        meta = (AllowPrivateAccess = "true")
    )
    UCameraComponent* TopDownCameraComponent;

    // 캐릭터와 카메라 사이의 거리를 유지하는 스프링 암
    UPROPERTY(
        VisibleAnywhere,
        BlueprintReadOnly,
        Category = "Components",
        meta = (AllowPrivateAccess = "true")
    )
    USpringArmComponent* CameraBoom;

protected:
    //------------------------플레이어 시야 설정------------------------
    
    // 로컬 플레이어의 카메라에 적용되는 시야 마스크 머터리얼
    UPROPERTY(EditDefaultsOnly, Category = "Player Vision")
    TObjectPtr<UMaterialInterface> VisionMaskMaterial;

    // 캐릭터 뒤쪽을 포함하는 주변 원형 시야의 최대 반경(cm).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Vision", meta = (ClampMin = "0.0", Units = "cm"))
    float VisionNearRadius = 200.0f;

    // 캐릭터 전방 좌우 45도, 총 90도 부채꼴 시야의 최대 거리(cm).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Vision", meta = (ClampMin = "0.0", Units = "cm"))
    float VisionForwardDistance = 1500.0f;

    // 시야 경계 안쪽에서 서서히 어두워지는 폭(cm). 0이면 선명한 경계를 사용.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Vision", meta = (ClampMin = "0.0", Units = "cm"))
    float VisionEdgeSoftness = 75.0f;

    // 각 시야별 검사 개수.
    // 각도를 361 등분해서 검사.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Vision|Wall Occlusion", meta = (ClampMin = "33", ClampMax = "721"))
    int32 VisionTraceSamples = 361;

    // 캐릭터 중심 높이를 기준으로 한 검사 높이(cm).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Vision|Wall Occlusion", meta = (Units = "cm"))
    float VisionTraceHeightOffset = 0.0f;

    // 이 채널을 차단하는 벽과 문이 전방 및 주변 시야를 막는다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Vision|Wall Occlusion")
    TEnumAsByte<ECollisionChannel> VisionTraceChannel = ECC_Visibility;

    //------------------------상호작용 애니메이션------------------------

    // 서버에서 모든 클라이언트로 수색 애니메이션 재생을 전달한다.
    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlaySearchAnimation();

    // 수색 애니메이션 몽타주는 캐릭터 Blueprint에서 재생한다.
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation|Interaction")
    void BP_PlaySearchAnimation();

    // 탈출구 상호작용 연출을 모든 클라이언트에 전달한다.
    UFUNCTION(NetMulticast, Reliable)
    void MulticastSetEscapeHoldAnimation(bool bStart);

    // 실제 애니메이션 재생과 로컬 입력 잠금은 Blueprint에서 처리한다.
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation|Escape")
    void BP_SetEscapeHoldAnimation(bool bStart);

private:
    //------------------------플레이어 시야 데이터 및 갱신------------------------

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> VisionMaskInstance;

    // 전방(첫 행)과 주변(둘째 행)의 충돌 거리와 표면 방향을 저장하는 실행 중 전용 텍스처.
    UPROPERTY(Transient)
    TObjectPtr<UCanvasRenderTarget2D> VisionTraceTarget;

    // R: 정규화된 충돌 거리, GBA: 0~1로 변환한 충돌면 법선.
    TArray<FLinearColor> VisionTraceData;

    void UpdateVisionOcclusion(const FVector& Origin, const FVector& Forward);

    UFUNCTION()
    void DrawVisionTraceDistances(UCanvas* Canvas, int32 Width, int32 Height);

    // 플레이어 시야 마스크를 업데이트 하는 함수.
    void UpdateVisionMask();
    // 플레이어 시야 마스크를 해제하는 함수.
    void RemoveVisionMask();

protected:
    //------------------------Enhanced Input------------------------

    
    //WASD 이동에 사용되는 Enhanced Input Action.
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

    // 경찰 / 도둑 공통 상호작용
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
    UInputAction* InteractAction;

    //------------------------WASD 이동------------------------

    // IA_Move 입력을 받아 WASD 이동을 처리하시고요
    void Move(const FInputActionValue& Value);

    //------------------------마우스 방향 회전 / 네트워크 동기화------------------------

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

    // 공격 입력 직전에도 사용할 수 있도록 마지막 마우스 목표 방향 보관
    float LastValidMouseAimYaw = 0.0f;

    //------------------------플레이어 역할 및 외형------------------------

    // 현재 Character와 CIPlayerState를 연결한다.
    void InitializePlayerRole();

    // PlayerState에서 최종 역할이 변경되었을 때 호출된다.
    UFUNCTION()
    void HandlePlayerRoleChanged(ECIPlayerRole NewRole);

    // PlayerState의 외형 정보가 변경되었을 때 호출된다.
    UFUNCTION()
    void HandleCharacterAppearanceChanged(
        int32 NewCharacterId,
        int32 NewHairColorId
    );

    // 실제 Skeletal Mesh와 머티리얼 적용은 Blueprint에서 처리한다.
    // AppearanceRole: 서버에서 확정된 경찰/도둑 역할
    // CharacterId: 서버에서 배정한 캐릭터 모델 번호
    // HairColorId: 경찰에게 배정한 머리 색상 번호
    UFUNCTION(BlueprintImplementableEvent, Category = "Appearance")
    void BP_ApplyCharacterAppearance(
        ECIPlayerRole AppearanceRole,
        int32 CharacterId,
        int32 HairColorId
    );

    //------------------------체력 동기화 및 탈락 처리------------------------

    // 서버에서 변경한 체력이 클라이언트에 복제되면 호출된다.
    // HUD에 체력 변경 사실을 알리는 데 사용한다.
    UFUNCTION()
    void OnRep_CurrentHealth();

    // 체력 0이 확정된 캐릭터의 이동을 정지한다.
    void ApplyEliminationMovementLock();

    //------------------------경찰 근접 공격------------------------
    
    // 경찰 근접공격
    void OnAttack();

    // 클릭한 순간의 마우스 방향을 서버에 전달한다.
    UFUNCTION(Server, Reliable)
    void ServerTryAttack(float AttackAimYaw);

    // 공격 판정과 동일한 방향으로 시각 효과를 재생한다.
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayPoliceAttack(float AttackAimYaw);

    // 클라이언트에서 서버 응답 없이 즉시 공격 연출 표시
    void ShowPoliceAttackVisual(float AttackAimYaw);

    // 공격 애니메이션 또는 이펙트를 Blueprint에서 연결하기 위한 이벤트
    UFUNCTION(BlueprintImplementableEvent, Category = "Police|Attack")
    void BP_PlayPoliceAttackVisual();

    // 공격이 뻗어나가는 거리 (cm)
    UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
        meta = (ClampMin = "10.0"))
    float PoliceAttackDistance = 80.0f;

    // 공격 판정 구체의 반경 (cm)
    UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
        meta = (ClampMin = "1.0"))
    float PoliceAttackRadius = 30.0f;

    // 공격 간 최소 시간 간격 (초)
    UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
        meta = (ClampMin = "0.0"))
    float PoliceAttackCooldown = 0.75f;

    // 공격 후 이동속도가 감소하는 지속 시간(초)
    UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
        meta = (ClampMin = "0.0"))
    float PoliceAttackSlowDuration = 0.4f;

    // 공격 후 이동속도 배율
    // 0.25는 기존 이동속도의 25%를 의미한다.
    UPROPERTY(EditDefaultsOnly, Category = "Police|Attack",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float PoliceAttackSpeedMultiplier = 0.25f;

    // 마지막 공격 시간 (서버에서 관리)
    float LastPoliceAttackTime = -1000.0f;

    // 로컬 공격 연출 중복 실행 방지용 시간
    float LastLocalPoliceAttackTime = -1000.0f;

    //------------------------피격 애니메이션------------------------

    // 서버에서 확정된 피격 연출을 모든 관련 클라이언트에 전달한다.
    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayHitAnimation();

    // 피해 확정 소리는 애니메이션과 따로 보냄. 체력이 0이 되는 타격에도 재생됨
    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayDamageSound();

    // 실제 피격 Montage 재생은 Character Blueprint에서 처리한다.
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation|Hit")
    void BP_PlayHitAnimation();

    //------------------------창문 넘기------------------------

    // 서버에서 승인한 창문 넘기 연출을 모든 클라이언트에 전달한다.
    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayVaultAnimation(
        float Distance,
        float Height,
        float VaultYaw,
        float Duration
    );

    // 실제 창문 넘기 애니메이션은 Blueprint에서 재생한다.
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation|Vault")
    void BP_PlayVaultAnimation();

// 창문을 넘는 데 걸리는 시간
    UPROPERTY(EditDefaultsOnly, Category = "Vault",
        meta = (ClampMin = "0.1"))
    float VaultMoveDuration = 0.45f;

    // 창문을 넘을 때 상승하는 높이
    UPROPERTY(EditDefaultsOnly, Category = "Vault",
        meta = (ClampMin = "0.0"))
    float VaultJumpHeight = 120.0f;

    // 서버에서 창문 넘기 진행 여부를 관리한다.
    bool bVaultMoveInProgress = false;

    // 창문 넘기 시작 위치와 착지 위치
    FVector VaultStartLocation = FVector::ZeroVector;
    FVector VaultTargetLocation = FVector::ZeroVector;

    // 비정상적으로 이동이 길어지는 것을 방지하기 위한 시간
    float VaultMovementTimeout = 0.0f;

    // 기존 평면 이동 설정을 복구하기 위한 변수
    bool bVaultPlaneSuspended = false;
    bool bSavedPlaneConstraint = true;

    // 점프 형태의 이동을 적용한다.
    bool ApplyVaultRootMotion(
        float Distance,
        float Height,
        float VaultYaw,
        float Duration
    );

    // 창문 넘기 진행 상태를 확인한다.
    void UpdateVaultMovement();

    // 창문 넘기를 종료하고 기존 이동 상태를 복구한다.
    void FinishVaultMovement();

    // 도둑 창문 넘기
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

    //------------------------아이템 / 상호작용------------------------

    void OnUseItem();
    void OnInteract();
    void OnInteractReleased();
};
