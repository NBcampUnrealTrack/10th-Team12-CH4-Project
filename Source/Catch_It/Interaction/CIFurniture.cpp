#include "CIFurniture.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ACIFurniture::ACIFurniture()
{
	PrimaryActorTick.bCanEverTick = false;

	// 서버의 상태를 클라이언트에 복제
	bReplicates = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	// 테스트용 큐브
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
}

bool ACIFurniture::CanInteract(AActor* Interactor) const
{
	//자식 클래스가 조건을 정해서 override
	return false;
}

void ACIFurniture::Interact(AActor* Interactor)
{
	// 자식 클래스에서 override
}

void ACIFurniture::OnItemResolved(AActor* Taker, bool bAccepted, EItemType ReplacedItem)
{
	// 필요한 자식 클래스에서 override
}