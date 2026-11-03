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