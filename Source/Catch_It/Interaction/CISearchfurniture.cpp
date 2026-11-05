#include "CISearchFurniture.h"
#include "Net/UnrealNetwork.h"

bool ACISearchFurniture::CanInteract(AActor* Interactor) const
{
	// 아직 수색 안 한 가구만 가능
	return !bSearched;
}

EItemType ACISearchFurniture::DecideItem() const
{
	//랜덤 아이템 뽑기 함수와 연결
	return ItemToGive;
}

void ACISearchFurniture::Interact(AActor* Interactor)
{
	// 서버에서만 실행, 이미 수색했으면 무시
	if (!HasAuthority() || bSearched)
	{
		return;
	}

	bSearched = true;
	OnRep_Searched(); // 서버에서는 RepNotify가 자동 호출되지 않음. 직접 호출

	const EItemType Item = DecideItem();
	UE_LOG(LogTemp, Log, TEXT("[Furniture][Server] %s searched by %s -> item: %s"),
		*GetName(), *GetNameSafe(Interactor), *UEnum::GetValueAsString(Item));

	// Interactor의 CIInventoryComponent::TryAcquireItem으로 전달
}

void ACISearchFurniture::OnRep_Searched()
{
	UE_LOG(LogTemp, Log, TEXT("[Furniture][%s] %s searched = %d"),
		GetNetMode() == NM_DedicatedServer ? TEXT("Server") : TEXT("Client"), *GetName(), bSearched ? 1 : 0);

	// 테스트를 위한 임시 연출: 화면이 있는 쪽에서만 크기를 절반으로 줄임
	if (bSearched && GetNetMode() != NM_DedicatedServer)
	{
		SetActorScale3D(GetActorScale3D() * 0.5f);
	}
}

void ACISearchFurniture::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACISearchFurniture, bSearched);
}