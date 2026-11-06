#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "CIItemTypes.generated.h"

 
// 아이템 종류
UENUM(BlueprintType)
enum class EItemType : uint8
{
	None,
	Taser,
	Detector,
	Trap,
	EnergyDrink,
	SmokeBomb,

	Key
};

// 아이템을 얻을 수 있는 역할
UENUM(BlueprintType)
enum class EItemOwnerRole : uint8
{
	Both,
	Police,
	Thief
};


// 아이템별 역할. 나중에 DataTable 조회로 바꿀 때 여기만 고치면 됨
inline EItemOwnerRole GetItemOwnerRole(EItemType Item)
{
	switch (Item)
	{
	case EItemType::Taser:       return EItemOwnerRole::Police; 
	case EItemType::Detector:    return EItemOwnerRole::Police;  
	case EItemType::Trap:        return EItemOwnerRole::Thief;  
	case EItemType::EnergyDrink: return EItemOwnerRole::Thief;  
	case EItemType::SmokeBomb:   return EItemOwnerRole::Thief;   
	case EItemType::Key:         return EItemOwnerRole::Thief;   
	default:                     return EItemOwnerRole::Both;
	}
}


	// 아이템 정보. DataTable로 넘기기
	USTRUCT(BlueprintType)
	struct FItemData : public FTableRowBase
{
	GENERATED_BODY()

	// 어떤 아이템인지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EItemType ItemType = EItemType::None;

	// 가구에서 이 아이템을 얻을 수 있는 역할
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EItemOwnerRole AllowedRole = EItemOwnerRole::Both;

};