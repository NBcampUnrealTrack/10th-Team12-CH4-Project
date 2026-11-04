#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CatchMenuDesignLibrary.generated.h"

/** 에디터에서 수정 가능한 UMG 위젯 트리를 만드는 함수 */
UCLASS()
class CATCH_IT_API UCatchMenuDesignLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="Catch It|Editor") static bool BuildMainMenuDesign();
};
