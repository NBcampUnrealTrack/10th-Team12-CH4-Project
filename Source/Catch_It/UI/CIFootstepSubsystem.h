#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "CIFootstepSubsystem.generated.h"

class ACatch_ItCharacter;

// 각 화면에서 복제된 캐릭터 이동을 읽어 발소리만 재생함. 이동 판정이나 RPC는 건드리지 않음
UCLASS()
class CATCH_IT_API UCIFootstepSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickable() const override;
    virtual void Deinitialize() override;
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
private:
    // 캐릭터마다 이동 거리와 직전 발소리를 따로 기억함
    struct FStepState
    {
        FVector PreviousLocation = FVector::ZeroVector;
        // 마지막 발소리 이후 실제로 걸은 거리임. 단위는 cm임
        float Travel = 0.f;
        double LastStepTime = -100.0;
        int32 PreviousSample = INDEX_NONE;
        bool bInitialized = false;
        bool bFirstStep = true;
    };
    // 캐릭터가 사라져도 참조 때문에 남아 있지 않도록 약한 참조로 관리함
    TMap<TWeakObjectPtr<ACatch_ItCharacter>, FStepState> Steps;
};
