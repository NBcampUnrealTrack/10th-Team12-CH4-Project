#include "State/CIPlayerState.h"
#include "Net/UnrealNetwork.h"

void ACIPlayerState::ServerSelectRole_Implementation(ECIPlayerRole NewRole)
{
	if (NewRole != ECIPlayerRole::Police && NewRole != ECIPlayerRole::Thief)
	{
		return;
	}

	PreferredRole = NewRole;
	OnRep_PreferredRole();
}

void ACIPlayerState::SetPlayerRole(ECIPlayerRole NewRole)
{
	if (!HasAuthority())
	{
		return;
	}

	PlayerRole = NewRole;
	OnRep_PlayerRole();
}

void ACIPlayerState::OnRep_PreferredRole()
{
	OnPreferredRoleChanged.Broadcast(PreferredRole);
}

void ACIPlayerState::OnRep_PlayerRole()
{
	OnPlayerRoleChanged.Broadcast(PlayerRole);
}

void ACIPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ACIPlayerState, PreferredRole);
	DOREPLIFETIME(ACIPlayerState, PlayerRole);
}