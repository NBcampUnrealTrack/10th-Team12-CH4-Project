#pragma once

#include "CoreMinimal.h"
#include "Interaction/CIEscapeDoor.h"
#include "CIRandomExitPoint.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIExitSelectionChanged, bool, bActive);

// 랜덤 선택은 여기서, 역할/열쇠/승리 판정은 팀원 탈출 액터에서 처리함
UCLASS()
class CATCH_IT_API ACIRandomExitPoint : public ACIEscapeDoor
{
    GENERATED_BODY()
public:
    ACIRandomExitPoint();
    // 선택된 출입구만 기존 탈출 상호작용을 허용함
    virtual bool CanInteract(AActor* Interactor) const override;
    virtual void Interact(AActor* Interactor) override;
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // 후보 ID는 맵 안에서 서로 다르게 지정함
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
    FName ExitId;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Exit")
    TObjectPtr<UStaticMeshComponent> DoorPanel;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Exit")
    TObjectPtr<UTextRenderComponent> ExitLabel;
    UPROPERTY(BlueprintAssignable, Category="Exit")
    FCIExitSelectionChanged OnSelectionChanged;

    UFUNCTION(BlueprintPure, Category="Exit")
    bool IsActiveExit() const { return SelectionRevision > 0 && bSelected; }
    UFUNCTION(BlueprintPure, Category="Exit")
    bool HasSelection() const { return SelectionRevision > 0 && bAppliedSelection; }

    // 서버의 배치 관리자만 호출함. 클라이언트는 복제된 결과를 표시함
    void SetSelected(bool bActive);
private:
    UFUNCTION()
    void OnRep_Selection();
    UPROPERTY(ReplicatedUsing=OnRep_Selection)
    bool bSelected = false;
    UPROPERTY(ReplicatedUsing=OnRep_Selection)
    int32 SelectionRevision = 0;
    bool bAppliedSelection = false;
};
