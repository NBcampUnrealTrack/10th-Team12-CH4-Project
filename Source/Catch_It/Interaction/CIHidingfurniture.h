#pragma once

#include "CoreMinimal.h"
#include "CIFurniture.h"
#include "CIHidingFurniture.generated.h"


// 은신 가구

UCLASS()
class ACIHidingFurniture : public ACIFurniture
{
	GENERATED_BODY()

public:
	virtual bool CanInteract(AActor* Interactor) const override;
	virtual void Interact(AActor* Interactor) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    // 서버가 은신을 승인했을 때만 현재 주변 플레이어에게 소리를 알림
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayHideSound();

	// 지금 이 가구 안에 숨어 있는 캐릭터 / 없을 시 nullptr
	UPROPERTY(ReplicatedUsing = OnRep_HiddenActor)
	TObjectPtr<AActor> HiddenActor = nullptr;

	// 테스트용
	UPROPERTY(EditAnywhere, Category = "Furniture|Debug")
	bool bIgnoreRoleForTest = false;

	UFUNCTION()
	void OnRep_HiddenActor();

	// 캐릭터를 숨김: true, 원래대로 되돌림: false
	void ApplyHiddenState(AActor* Who, bool bHide);

	//. 숨어 있던 도둑을 체포 처리
	void ArrestHider(AActor* Police);

private:
	// 마지막으로 숨김을 적용해 둔 캐릭터
	TWeakObjectPtr<AActor> AppliedHider;

	// 숨기기 전 캐릭터의 중력
	float SavedGravityScale = 1.f;
};