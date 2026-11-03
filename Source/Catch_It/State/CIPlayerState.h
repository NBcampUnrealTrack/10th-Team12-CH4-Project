#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "GameMode/CITypes.h"
#include "CIPlayerState.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIOnRoleChanged, ECIPlayerRole, NewRole); // 역할이 바뀌면 알림
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIOnWinCountChanged, int32, NewWinCount); // 점수가 바뀌면 알림

UCLASS()
class CATCH_IT_API ACIPlayerState : public APlayerState
{
	GENERATED_BODY()
	
public:
	UFUNCTION(Server, Reliable, BlueprintCallable)
	void ServerSelectRole(ECIPlayerRole NewRole); // 클라이언트가 선택한 역할을 서버에 전달

	void SetPlayerRole(ECIPlayerRole NewRole); // 역할 확정

	UPROPERTY(BlueprintAssignable)
	FCIOnRoleChanged OnPreferredRoleChanged; // 희망 역할이 바뀌었을 때

	UPROPERTY(BlueprintAssignable)
	FCIOnRoleChanged OnPlayerRoleChanged; // 최종 역할이 확정됐을 때

	UPROPERTY(ReplicatedUsing = OnRep_PreferredRole, BlueprintReadOnly)
	ECIPlayerRole PreferredRole = ECIPlayerRole::None; // 플레이어가 고른 희망 역할

	UPROPERTY(ReplicatedUsing = OnRep_PlayerRole, BlueprintReadOnly)
	ECIPlayerRole PlayerRole = ECIPlayerRole::None; // 서버가 확정한 최종 역할

protected:
	UFUNCTION()
	void OnRep_PreferredRole(); // 바뀐 희망 역할이 클라이언트에 도착하면 호출

	UFUNCTION()
	void OnRep_PlayerRole(); // 결정된 최종 역할이 클라이언트에 도착하면 호출

	//virtual void CopyProperties(APlayerState* PlayerState) override; // 맵 이동시 새 PlayerState로 값 복사

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override; // 복제할 변수 등록
};
