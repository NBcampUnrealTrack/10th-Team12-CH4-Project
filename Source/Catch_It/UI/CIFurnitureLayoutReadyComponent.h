#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CIFurnitureLayoutReadyComponent.generated.h"

// 플레이어 컨트롤러에 서버가 붙임. 소유한 클라이언트만 배치 수신 완료를 보고함
UCLASS()
class CATCH_IT_API UCIFurnitureLayoutReadyComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCIFurnitureLayoutReadyComponent();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UFUNCTION(Server, Reliable)
    void ServerConfirmLayout(int32 Revision);
    int32 LastReportedRevision = 0;
    // 준비 대기 동안 추가한 이동 잠금만 나중에 한 번 해제함
    bool bHoldingMovement = false;
};
