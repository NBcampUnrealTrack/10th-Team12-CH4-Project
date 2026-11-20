#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CITaserBeamEffect.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

// 테이저 판정이 끝난 뒤 잠깐 보여주는 전용 연출임. 충돌이나 감속 판정은 없음
UCLASS(NotBlueprintable)
class CATCH_IT_API ACITaserBeamEffect : public AActor
{
    GENERATED_BODY()
public:
    ACITaserBeamEffect();

    // 서버가 실제로 사용한 선의 양 끝만 받아 양쪽 화면에 같은 범위로 보여줌
    UFUNCTION(BlueprintCallable, Category = "Effects", meta = (WorldContext = "Context"))
    static ACITaserBeamEffect* SpawnBeam(UObject* Context, FVector Start, FVector End, bool bHit);

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY(Replicated)
    FVector_NetQuantize BeamStart;
    UPROPERTY(Replicated)
    FVector_NetQuantize BeamEnd;
    UPROPERTY(Replicated)
    bool bImpact = false;

    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> Core;
    UPROPERTY()
    TObjectPtr<UInstancedStaticMeshComponent> Arcs;
    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> ArcMaterial;

    float Age = 0.f;
    float NextJitterTime = 0.f;
    static constexpr float Duration = .42f;
    void RebuildBolts();
    void AddSegment(UInstancedStaticMeshComponent* Mesh, const FVector& A, const FVector& B, float Radius);
};
