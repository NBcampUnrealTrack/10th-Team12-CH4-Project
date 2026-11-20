#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CIPoliceExitGate.generated.h"
class UBoxComponent;
class APawn;

// 전방(+X)은 박물관 쪽임. 안에 있는 캐릭터만 한 번 통과시키는 출구임
UCLASS()
class CATCH_IT_API ACIPoliceExitGate : public AActor
{
    GENERATED_BODY()
public:
    ACIPoliceExitGate();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY(VisibleAnywhere, Category="Gate")
    TObjectPtr<UBoxComponent> Barrier;
    TSet<TWeakObjectPtr<APawn>> SeenPawns;
    TSet<TWeakObjectPtr<APawn>> AllowedToExit;
};
