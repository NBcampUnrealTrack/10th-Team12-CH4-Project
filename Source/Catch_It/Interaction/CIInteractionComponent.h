#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CIInteractionComponent.generated.h"


class ACIEscapeDoor;

// 서버가 재수색을 확인한 뒤 본인 HUD에 알려주는 이벤트임
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCIOnAlreadySearched);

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

	// 재수색 입력 결과를 본인 HUD에만 알려줌
	UPROPERTY(BlueprintAssignable, Category = "Interaction|UI")
	FCIOnAlreadySearched OnAlreadySearched;

	// F키를 놓았을 때 진행 중인 탈출 상호작용을 취소한다.
	void StopInteract();

    // 탈출구가 승인한 시작/취소 상태만 해당 플레이어 화면에 전달함
    void NotifyEscapeHold(ACIEscapeDoor* Door, bool bHolding, double ServerStartTime, float Duration);

    // 서버 시각으로 남은 시간을 구함. UI 값으로 탈출 성공을 판정하지는 않음
    UFUNCTION(BlueprintPure, Category = "Interaction|UI")
    bool GetEscapeHoldUI(float& Remaining, float& Duration) const;

protected:
	// 이 컴포넌트를 소유한 클라이언트에만 전달함. 상대 화면에는 알림 안 띄움
	UFUNCTION(Client, Reliable)
	void ClientNotifyAlreadySearched();

    // 이 컴포넌트를 소유한 클라이언트에만 유지 시간 안내를 보냄
    UFUNCTION(Client, Reliable)
    void ClientSetEscapeHold(ACIEscapeDoor* Door, bool bHolding, double ServerStartTime, float Duration);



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
	float InteractRange = 140.f;

	// 정면 기준 좌우 허용 각도(수색가구)
	UPROPERTY(EditAnywhere, Category = "Interaction|Search",
		meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float SearchHalfAngle = 50.f;


	// 가구 메시가 이 채널에 Overlap 또는 Block 이어야 감지
	UPROPERTY(EditAnywhere, Category = "Interaction")
	TEnumAsByte<ECollisionChannel> InteractChannel = ECC_Visibility;

	// 클라이언트가 F키를 놓은 사실을 서버에 전달한다.
	UFUNCTION(Server, Reliable)
	void ServerStopInteract();

	/*
	// 테스트용 | true면 이 컴포넌트가 F키를 직접 바인딩.  F키 바인딩 이후 지워도 됨
	UPROPERTY(EditAnywhere, Category = "Interaction|Debug")
	bool bBindDebugFKey = true;

private:
	// 테스트용 F키 연결을 InputComponent가 생길 때까지 반복 시도하는 타이머.  F키 바인딩 이후 지워도 됨
	FTimerHandle DebugKeyTimer;
	*/

private:

	// 서버에서 현재 F키를 누르고 있는 탈출구를 기억한다.
	TWeakObjectPtr<ACIEscapeDoor> ActiveEscapeDoor;

    // 아래 값은 내 화면 표시용임. 실제 개방 타이머는 탈출구에 그대로 있음
    UPROPERTY(Transient)
    TWeakObjectPtr<ACIEscapeDoor> PresentedEscapeDoor;
    double PresentedEscapeStart = 0.0;
    float PresentedEscapeDuration = 0.f;
    bool bEscapeUILocallyCancelled = false;
};
