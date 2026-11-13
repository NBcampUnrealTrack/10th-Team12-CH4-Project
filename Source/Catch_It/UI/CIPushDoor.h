#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "CIPushDoor.generated.h"

class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class CATCH_IT_API ACIPushDoor : public AActor
{
    GENERATED_BODY()

public:
    ACIPushDoor();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    // 닫힌 문에 플레이어가 닿으면 서버에서 열 방향 정함
    UFUNCTION()
    void HandleDoorHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

    // 서버에서 받은 문 상태로 각 화면의 회전이랑 충돌 맞춤
    UFUNCTION()
    void OnRep_DoorState();

    // 실제로 열린 순간/닫힌 순간만 알림. 늦게 접속한 쪽에서 옛날 소리 안 나게 함
    // 서버에서 호출하면 현재 관련 클라이언트에서도 재생함. 문 상태 복제와는 별개임
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayDoorSound(bool bOpening);

    // 서버에서 문 상태 바꾸고 클라이언트로 전달
    void SetDoorState(int8 NewState);
    // 문턱이 비었으면 닫고, 막혀 있으면 잠깐 뒤에 다시 확인
    void TryClose();
    void ScheduleClose(float Delay);
    // 닫힐 문짝 자리에 캐릭터가 있는지 확인
    bool IsDoorwayOccupied() const;

    UPROPERTY(VisibleAnywhere, Category = "Door")
    TObjectPtr<USceneComponent> Frame;

    // 문짝이 돌아가는 경첩 기준점
    UPROPERTY(VisibleAnywhere, Category = "Door")
    TObjectPtr<USceneComponent> Hinge;

    UPROPERTY(VisibleAnywhere, Category = "Door")
    TObjectPtr<UStaticMeshComponent> DoorLeaf;

    UPROPERTY(EditAnywhere, Category = "Door", meta = (ClampMin = "75.0", ClampMax = "110.0"))
    float OpenAngle = 95.0f;

    UPROPERTY(EditAnywhere, Category = "Door", meta = (ClampMin = "30.0"))
    float SwingSpeed = 360.0f;

    // 완전히 열린 뒤 자동으로 닫힐 때까지 기다리는 시간(초)
    UPROPERTY(EditAnywhere, Category = "Door", meta = (ClampMin = "0.1"))
    float AutoCloseDelay = 2.0f;

    FTimerHandle AutoCloseTimer;

    // 0: 닫힘, ±1: 여는 중/열림, ±2: 닫는 중. 부호는 열리는 방향
    UPROPERTY(ReplicatedUsing = OnRep_DoorState)
    int8 DoorState = 0;
};

