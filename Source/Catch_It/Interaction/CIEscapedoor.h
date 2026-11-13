#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CIInteractable.h"
#include "CIEscapeDoor.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEscapeInteracted, AActor*, Escaper);
// 탈출구
UCLASS()
class ACIEscapeDoor : public AActor, public ICIInteractable
{
	GENERATED_BODY()

public:
	ACIEscapeDoor();

	virtual bool CanInteract(AActor* Interactor) const override;
	virtual void Interact(AActor* Interactor) override;

	// Escaper: 탈출구를 이용한 캐릭터
	UPROPERTY(BlueprintAssignable, Category = "Escape")
	FOnEscapeInteracted OnEscapeInteracted;

protected:
	// 상호작용 감지용 콜리전
	UPROPERTY(VisibleAnywhere, Category = "Escape")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// 테스트용 | true면 역할을 무시
	UPROPERTY(EditAnywhere, Category = "Escape|Debug")
	bool bIgnoreRoleForTest = false;

	// 이미 탈출이 처리됐는지
	bool bUsed = false;
};