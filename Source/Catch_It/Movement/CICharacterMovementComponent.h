// Fill out your copyright notice in the Description page of Project Settings.


#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CICharacterMovementComponent.generated.h"

/**
 * 주요 기능
 * 1. 경찰과 도둑의 기본 이동 속도를 다르게 설정 (어렵다......)
 * 2. 캐릭터가 바라보는 방향과 반대로 이동하면 감속 (이건 더 어렵다.....)
 */
UCLASS(ClassGroup = (Movement), meta = (BlueprintSpawnableComponent))
class CATCH_IT_API UCICharacterMovementComponent
    : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:

    // 현재 이동 상태에 따라 최대 이동 속도를 계산한다.
    virtual float GetMaxSpeed() const override;

    // 경찰 기본 이동 속도
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement|Role",
        meta = (ClampMin = "0.0"))
    float PoliceWalkSpeed = 520.0f;

    // 도둑 기본 이동 속도
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement|Role",
        meta = (ClampMin = "0.0"))
    float ThiefWalkSpeed = 600.0f;

    // 역할이 아직 지정되지 않은 경우의 기본 이동 속도
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement|Role",
        meta = (ClampMin = "0.0"))
    float UnassignedWalkSpeed = 520.0f;

    // 뒷걸음질 이동 속도 비율 [THX 레딧]
    // 1.0 = 감속 없음
    // 0.65 = 기본 속도의 65%
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement|Direction",
        meta = (ClampMin = "0.05", ClampMax = "1.0"))
    float BackwardSpeedMultiplier = 0.65f;
};
