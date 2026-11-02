#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CatchMenuDesignLibrary.generated.h"

/** Editor-only authoring entry point. Produces a normal editable UMG designer tree. */
UCLASS()
class CATCH_IT_API UCatchMenuDesignLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="Catch It|Editor") static bool BuildMainMenuDesign();
};
