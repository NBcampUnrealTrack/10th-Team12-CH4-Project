#include "UI/CILanguageSubsystem.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Misc/ConfigCacheIni.h"

void UCILanguageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (IsRunningDedicatedServer()) return;
    FString Language = TEXT("en");
    GConfig->GetString(TEXT("CatchIt.Localization"), TEXT("Language"), Language, GGameUserSettingsIni);
    // 이전 설정이 없으면 영어로 시작함. 지원하지 않는 값은 영어로 되돌림
    FInternationalization::Get().SetCurrentLanguage(Language == TEXT("ko") ? TEXT("ko") : TEXT("en"));
}

bool UCILanguageSubsystem::SetLanguage(const FString& Language)
{
    if (Language != TEXT("ko") && Language != TEXT("en")) return false;
    if (!FInternationalization::Get().SetCurrentLanguage(Language)) return false;
    GConfig->SetString(TEXT("CatchIt.Localization"), TEXT("Language"), *Language, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
    return true;
}

FString UCILanguageSubsystem::GetLanguage() const
{
    return FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName();
}
