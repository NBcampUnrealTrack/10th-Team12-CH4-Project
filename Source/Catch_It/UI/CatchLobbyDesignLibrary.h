#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CatchLobbyDesignLibrary.generated.h"
UCLASS()
class CATCH_IT_API UCatchLobbyDesignLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Catch It|Editor")
    static bool BuildLobbyDesign();
};
