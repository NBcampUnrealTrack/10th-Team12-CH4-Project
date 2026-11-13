//어우 졸라 어렵네...

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CIVaultWindow.generated.h"

class UStaticMeshComponent;
class ACharacter;


// 도둑 전용 창문 넘기 액터
UCLASS()
class CATCH_IT_API ACIVaultWindow : public AActor
{
    GENERATED_BODY()

public:

    ACIVaultWindow();

  
    // 캐릭터가 창문을 넘을 수 있는 범위에 있는지 확인한다.
    bool IsWithinVaultRange(const ACharacter* Character) const;

    // 창문 넘기 실행
    bool TryVault(ACharacter* Character);

private:
    // 경찰과 도둑 모두의 일반 이동을 막는 창턱
    UPROPERTY(VisibleAnywhere, Category = "Window")
    TObjectPtr<UStaticMeshComponent> Sill;

    // 창문 중심에서 앞뒤로 접근할 수 있는 최대 거리 (cm)
    UPROPERTY(EditAnywhere, Category = "Window|Vault",
        meta = (ClampMin = "50.0"))
    float MaxApproachDistance = 180.0f;

    // 창문 중심에서 좌우로 허용할 거리 (cm)
    // 창문 길이의 절반 정도를 기준으로 설정한다.
    UPROPERTY(EditAnywhere, Category = "Window|Vault",
        meta = (ClampMin = "10.0"))
    float WindowHalfWidth = 100.0f;

    // 캐릭터와 창문 사이에 허용할 최대 높이 차이 (cm)
    UPROPERTY(EditAnywhere, Category = "Window|Vault",
        meta = (ClampMin = "0.0"))
    float MaxVerticalDifference = 180.0f;

    // 창문 중심에서 반대편 착지 위치까지의 기본 거리 (cm)
    UPROPERTY(EditAnywhere, Category = "Window|Vault",
        meta = (ClampMin = "50.0"))
    float LandingDistance = 160.0f;

    // 창턱 및 캐릭터 캡슐과 겹치지 않도록 추가할 여유 거리 (cm)
    UPROPERTY(EditAnywhere, Category = "Window|Vault",
        meta = (ClampMin = "0.0"))
    float LandingClearance = 20.0f;
};
