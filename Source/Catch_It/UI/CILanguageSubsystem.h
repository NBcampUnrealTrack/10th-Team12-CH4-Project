#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CILanguageSubsystem.generated.h"

UCLASS()
class CATCH_IT_API UCILanguageSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    // 언어는 각 플레이어 PC에만 저장함. 서버나 다른 플레이어 설정은 바꾸지 않음
    bool SetLanguage(const FString& Language);
    FString GetLanguage() const;
};
