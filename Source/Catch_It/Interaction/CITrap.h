#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameMode/CITypes.h"
#include "CITrap.generated.h"

class USphereComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTrapTriggered, AActor*, Victim);

UCLASS()
class ACITrap : public AActor
{
	GENERATED_BODY()

public:
	ACITrap();
	
	// 설치한 플레이어의 역할을 정함
	void InitTrap(AActor* InPlacer, ECIPlayerRole InPlacerRole, bool bInIgnoreRole);

	UPROPERTY(BlueprintAssignable, Category = "Trap")
	FOnTrapTriggered OnTrapTriggered;

protected:
	virtual void BeginPlay() override;

	// 밟았는가를 감지하는 루트컴포넌트
	UPROPERTY(VisibleAnywhere, Category = "Trap")
	TObjectPtr<USphereComponent> TriggerSphere;

	// 발판 형태
	UPROPERTY(VisibleAnywhere, Category = "Trap")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// 작동 반경
	UPROPERTY(EditDefaultsOnly, Category = "Trap")
	float TriggerRadius = 60.f;

	// 밟은 캐릭터가 움직이지 못하는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Trap")
	float RootDuration = 2.f;

	// 덫 위에 머물게 하기 위해 이동 속도 0 처리ㅣ
	UPROPERTY(EditDefaultsOnly, Category = "Trap", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RootSpeedMultiplier = 0.f;

	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	// 밟은 플레이어가 설치한 플레이어와 다른 역할인지
	bool IsValidVictim(const AActor* Other) const;

	// 작동시키고 덫 소모 
	void TryTrigger(AActor* Other);

	// 발판을 설치한 플레이어의 역할
	TWeakObjectPtr<AActor> Placer;
	ECIPlayerRole PlacerRole = ECIPlayerRole::None;

	// 테스트용 역할 무시
	bool bIgnoreRole = false;

	// 중복 작동 방지를 위한 이미 작동했는가
	bool bTriggered = false;
};