// 박성빈 작업시작

#include "State/CIPlayerState.h"
#include "Net/UnrealNetwork.h"

void ACIPlayerState::ServerSelectRole_Implementation(ECIPlayerRole NewRole)
{
	if (NewRole != ECIPlayerRole::Police && NewRole != ECIPlayerRole::Thief) // 도둑, 경찰이 아닐경우 리턴
	{
		return;
	}

	PreferredRole = NewRole; // 희망 역할 저장
	OnRep_PreferredRole(); // 희망 역할 델리게이트
}

void ACIPlayerState::SetPlayerRole(ECIPlayerRole NewRole)
{
	if (!HasAuthority()) // 서버가 아니면 리턴
	{
		return;
	}

	PlayerRole = NewRole; // 최종 역할 저장
	OnRep_PlayerRole(); // 최종 역할 델리게이트
}

void ACIPlayerState::OnRep_PreferredRole() // 희망 역할 델리게이트
{
	OnPreferredRoleChanged.Broadcast(PreferredRole);
}

void ACIPlayerState::OnRep_PlayerRole() // 최종 역할 델리게이트
{
	OnPlayerRoleChanged.Broadcast(PlayerRole);
}

void ACIPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const // 복제 목록 등록
{
	// 부모 클래스 복제
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// 만든 변수 복제
	DOREPLIFETIME(ACIPlayerState, PreferredRole);
	DOREPLIFETIME(ACIPlayerState, PlayerRole);
}

void ACIPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState); // 부모 클래스 복사

	if (ACIPlayerState* NewPlayerState = Cast<ACIPlayerState>(PlayerState)) // 새 PlayerState가 우리 클래스일 때만 희망 역할 복사
	{
		NewPlayerState->PreferredRole = PreferredRole;
	}
}