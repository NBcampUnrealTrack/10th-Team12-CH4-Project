#include "UI/CIFurnitureLayoutReadyComponent.h"
#include "UI/CIFurnitureLayoutManager.h"
#include "GameFramework/PlayerController.h"
#include "State/CIGameStateBase.h"
#include "Engine/World.h"

UCIFurnitureLayoutReadyComponent::UCIFurnitureLayoutReadyComponent()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.1f;
}

void UCIFurnitureLayoutReadyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    APlayerController* Player = Cast<APlayerController>(GetOwner());
    if (!Player || !Player->IsLocalController()) return;
    const ACIFurnitureLayoutManager* Manager = ACIFurnitureLayoutManager::Find(GetWorld());
    const ACIGameStateBase* State = GetWorld()->GetGameState<ACIGameStateBase>();
    // 배치와 참가자 준비가 끝날 때까지 이동만 잠금. 멀티플레이 월드는 계속 돌아감
    const bool bWaiting = Manager && State && State->Phase == ECIMatchPhase::WaitingForPlayers;
    if (bWaiting != bHoldingMovement)
    {
        Player->SetIgnoreMoveInput(bWaiting);
        bHoldingMovement = bWaiting;
    }
    // 실제 가구와 충돌까지 받은 뒤 소유한 컨트롤러로 서버에 확인 보냄
    if (Manager && Manager->GetLayoutRevision() != LastReportedRevision && Manager->HasLocalLayout())
    {
        LastReportedRevision = Manager->GetLayoutRevision();
        ServerConfirmLayout(LastReportedRevision);
        UE_LOG(LogTemp, Display, TEXT("[FurnitureLayout] Local layout received: revision=%d signature=%s"),
            LastReportedRevision, *Manager->GetLayoutSignature());
    }
}

void UCIFurnitureLayoutReadyComponent::ServerConfirmLayout_Implementation(int32 Revision)
{
    if (ACIFurnitureLayoutManager* Manager = ACIFurnitureLayoutManager::Find(GetWorld()))
    {
        Manager->ConfirmPlayer(Cast<APlayerController>(GetOwner()), Revision);
    }
}

void UCIFurnitureLayoutReadyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (bHoldingMovement)
    {
        if (APlayerController* Player = Cast<APlayerController>(GetOwner())) Player->SetIgnoreMoveInput(false);
        bHoldingMovement = false;
    }
    Super::EndPlay(EndPlayReason);
}
