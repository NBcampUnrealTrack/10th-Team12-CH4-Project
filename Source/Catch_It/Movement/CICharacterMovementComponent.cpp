// Fill out your copyright notice in the Description page of Project Settings.
// 레딧은 신 인가? 

#include "Movement/CICharacterMovementComponent.h"

#include "Catch_ItCharacter.h"
#include "GameMode/CITypes.h"

/**
 * 캐릭터의 최대 이동 속도를 반환한다.
 *
 * 경찰 / 도둑의 기본 속도를 구분하고,
 * 캐릭터 정면과 실제 이동 입력 방향을 비교해
 * 뒷걸음질 감속을 적용한다.
 */
float UCICharacterMovementComponent::GetMaxSpeed() const
{
    if (!IsMovingOnGround())
    {
        return Super::GetMaxSpeed();
    }
    // 현재 이동 컴포넌트를 사용하는 캐릭터 확인
    const ACatch_ItCharacter* CatchCharacter =
        Cast<ACatch_ItCharacter>(CharacterOwner);

    if (!CatchCharacter)
    {
        return Super::GetMaxSpeed();
    }

    
    // 역할별 기본 이동 속도
    float BaseSpeed = UnassignedWalkSpeed;

    switch (CatchCharacter->CurrentPlayerRole)
    {
    case ECIPlayerRole::Police:

        // 경찰 기본 속도
        BaseSpeed = PoliceWalkSpeed;
        break;

    case ECIPlayerRole::Thief:

        // 도둑 기본 속도
        BaseSpeed = ThiefWalkSpeed;
        break;

    default:

        // 역할이 지정되지 않은 경우의 기본 이동속도
        BaseSpeed = UnassignedWalkSpeed;
        break;
    }

    // 경찰 공격 후딜레이 감속
    // 공격 중에는 기본 이동속도에 공격 감속 배율을 적용한다.
    if (CatchCharacter->CurrentPlayerRole == ECIPlayerRole::Police)
    {
        BaseSpeed *=
            CatchCharacter->GetPoliceAttackMovementMultiplier();
    }

    // 2. WASD 입력 방향 확인
    // CharacterMovement가 계산한 현재 가속도
    const FVector MovementAcceleration =
        GetCurrentAcceleration();

    // 이동 입력이 없으면 감속을 적용하지 않는다.
    if (MovementAcceleration.IsNearlyZero())
    {
        return BaseSpeed;
    }

    // 입력 방향을 수평 벡터로 정규화한다.
    const FVector MoveDirection =
        MovementAcceleration.GetSafeNormal2D();

    // 현재 캐릭터가 바라보는 정면 방향
    const FVector ForwardDirection =
        CatchCharacter->GetActorForwardVector().GetSafeNormal2D();

    // 방향 계산이 불가능하면 기본 속도를 반환한다.
    if (MoveDirection.IsNearlyZero() ||
        ForwardDirection.IsNearlyZero())
    {
        return BaseSpeed;
    }

    // 3. 이동 방향과 바라보는 방향 비교

    // 내적(Dot Product) 계산 (뭔 소리인지 모르겠음...)
    
    //  1.0 : 정면 방향 이동
    //  0.0 : 좌우 방향 이동
    // -1.0 : 완전히 반대 방향 이동
    const float DirectionDot = FMath::Clamp(
        FVector::DotProduct(
            ForwardDirection,
            MoveDirection
        ),
        -1.0f,
        1.0f
    );

    // 기본적으로 속도는 100%
    float SpeedMultiplier = 1.0f;

    // 뒷걸음질 감속
    // 캐릭터가 바라보는 방향의 반대쪽으로 이동할 때만 감속을 적용한다.
    if (DirectionDot < 0.0f)
    {
        // 완전히 뒤로 이동하면 BackwardSpeedMultiplier 적용
        //
        // EX: BackwardSpeedMultiplier = 0.65
        //
        // 정면 이동     -> 100%
        // 측면 이동     -> 100%
        // 대각선 후진   -> 약 75%
        // 완전한 후진   -> 65%
        SpeedMultiplier = FMath::Lerp(
            1.0f,
            FMath::Clamp(
                BackwardSpeedMultiplier,
                0.05f,
                1.0f
            ),
            -DirectionDot
        );
    }
    // 최대 이동 속도
    return BaseSpeed * SpeedMultiplier;
}
