#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CIInteractionComponent.generated.h"

UCLASS(ClassGroup = (Interaction), meta = (BlueprintSpawnableComponent))
class UCIInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCIInteractionComponent();

	// F키 입력에서 호출한다. 캐릭터와 연결
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void TryInteract();

	// 수색할 때 쓰는 범위 안에 이 액터가 있는지 확인함
	bool IsActorInInteractRange(const AActor* Target) const;

protected:


	// 내 화면에서 조종 중인 캐릭터인가?
	bool IsLocallyControlledOwner() const;

	/*
	// 테스트용 | F키 연결 테스트용. F키 바인딩 이후 지워도 됨
	void TryBindDebugKey();
	*/
	
	// 클라이언트 -> 서버: F 눌림 요청. 대상은 서버가 직접 찾음
	UFUNCTION(Server, Reliable)
	void ServerInteract();

	// 상호작용 가능 거리
	UPROPERTY(EditAnywhere, Category = "Interaction")
	float InteractRange = 150.f;

	// 가구 메시가 이 채널에 Overlap 또는 Block 이어야 감지
	UPROPERTY(EditAnywhere, Category = "Interaction")
	TEnumAsByte<ECollisionChannel> InteractChannel = ECC_Visibility;

	/*
	// 테스트용 | true면 이 컴포넌트가 F키를 직접 바인딩.  F키 바인딩 이후 지워도 됨
	UPROPERTY(EditAnywhere, Category = "Interaction|Debug")
	bool bBindDebugFKey = true;

private:
	// 테스트용 F키 연결을 InputComponent가 생길 때까지 반복 시도하는 타이머.  F키 바인딩 이후 지워도 됨
	FTimerHandle DebugKeyTimer;
	*/

};
