#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CIVaultWindow.generated.h"

class UStaticMeshComponent;

// 도둑만 넘을 수 있는 창문. 경찰은 일반 문으로 돌아가야 함
UCLASS()
class CATCH_IT_API ACIVaultWindow : public AActor
{
    GENERATED_BODY()

public:
    ACIVaultWindow();

private:
    // 서버에서 역할이랑 착지 공간 확인하고 도둑을 반대편으로 이동
    UFUNCTION()
    void HandleSillHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

    // 평소에는 이동을 막고, 닿으면 창턱 충돌 감지
    UPROPERTY(VisibleAnywhere, Category = "Window")
    TObjectPtr<UStaticMeshComponent> Sill;
};
