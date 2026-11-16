#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "GameMode/CITypes.h"
#include "CIPlayerState.generated.h"

// 서버가 배정하고 모든 클라이언트에 복제할 캐릭터 외형 정보
USTRUCT(BlueprintType)
struct FCICharacterAppearance
{
	GENERATED_BODY()

	// 경찰은 0, 도둑은 캐릭터 목록의 인덱스
	UPROPERTY(BlueprintReadOnly)
	int32 CharacterId = INDEX_NONE;

	// 경찰 머리 색상 번호. 도둑은 사용하지 않는다.
	UPROPERTY(BlueprintReadOnly)
	int32 HairColorId = INDEX_NONE;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIOnRoleChanged, ECIPlayerRole, NewRole);	// 역할이 바뀌면 알림
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCIOnLobbyReadyChanged, bool, bNewReady);	// 준비 상태가 바뀌면 알림
// 외형 정보가 변경되면 Character에 알려주는 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCIOnAppearanceChanged, int32, NewCharacterId, int32, NewHairColorId);

UCLASS()
class CATCH_IT_API ACIPlayerState : public APlayerState
{
	GENERATED_BODY()
	
public:
    UPROPERTY(BlueprintAssignable)
    FCIOnLobbyReadyChanged OnLobbyReadyChanged;	// 클라이언트의 준비 상태가 바뀌었을 때

	UPROPERTY(BlueprintAssignable)
	FCIOnRoleChanged OnPreferredRoleChanged;	// 희망 역할이 바뀌었을 때

	UPROPERTY(BlueprintAssignable)
	FCIOnRoleChanged OnPlayerRoleChanged;		// 최종 역할이 확정됐을 때

	UPROPERTY(ReplicatedUsing = OnRep_PreferredRole, BlueprintReadOnly)
	ECIPlayerRole PreferredRole = ECIPlayerRole::None;	// 플레이어가 고른 희망 역할

	UPROPERTY(ReplicatedUsing = OnRep_PlayerRole, BlueprintReadOnly)
	ECIPlayerRole PlayerRole = ECIPlayerRole::None;		// 서버가 확정한 최종 역할

	UPROPERTY(ReplicatedUsing = OnRep_LobbyReady, BlueprintReadOnly)
	bool bLobbyReady = false;

	// 모든 클라이언트가 동일한 캐릭터 외형을 표시하기 위한 복제 데이터
	UPROPERTY(
		ReplicatedUsing = OnRep_CharacterAppearance,
		BlueprintReadOnly,
		Category = "Appearance"
	)
	FCICharacterAppearance CharacterAppearance;

	// Character가 외형 변경을 감지할 때 사용하는 이벤트
	UPROPERTY(BlueprintAssignable, Category = "Appearance")
	FCIOnAppearanceChanged OnCharacterAppearanceChanged;

public:
	UFUNCTION(Server, Reliable, BlueprintCallable)
	void ServerSelectRole(ECIPlayerRole NewRole);	// 클라이언트가 선택한 역할을 서버에 전달

	UFUNCTION(Server, Reliable, BlueprintCallable)
	void ServerSetLobbyReady(bool bNewReady);		// 클라이언트가 준비 상태를 서버에 전달

	void SetPlayerRole(ECIPlayerRole NewRole);		// 역할 확정

protected:
    UFUNCTION()
    void OnRep_LobbyReady();

	UFUNCTION()
	void OnRep_PreferredRole(); // 바뀐 희망 역할이 클라이언트에 도착하면 호출

	UFUNCTION()
	void OnRep_PlayerRole(); // 결정된 최종 역할이 클라이언트에 도착하면 호출

	virtual void CopyProperties(APlayerState* PlayerState) override; // 맵 이동시 새 PlayerState로 값 복사

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override; // 복제할 변수 등록

	// 서버에서 외형 정보가 복제되었을 때 호출
	UFUNCTION()
	void OnRep_CharacterAppearance();
};
