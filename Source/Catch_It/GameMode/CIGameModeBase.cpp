#include "GameMode/CIGameModeBase.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"
#include "UI/CIMatchHUD.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if WITH_EDITOR
static TAutoConsoleVariable<int32> CVarCIHUDPreview(
    TEXT("ci.HUDPreview"), 0, TEXT("Enable temporary roles and a countdown in the museum PIE session."));
#endif


ACIGameModeBase::ACIGameModeBase()
{
	//GameModeBase의 멤버 변수들 설정. 이것들을 통해 gamemode가 시작될 때 gamestate 스폰, 플레이어가 접속할 때마다 playerstate 스폰.
	//StaticClass() : 클래스의 정보를 담은 객체 반환.
	GameStateClass = ACIGameStateBase::StaticClass(); 
	PlayerStateClass = ACIPlayerState::StaticClass();
	HUDClass = ACIMatchHUD::StaticClass();
}
void ACIGameModeBase::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

#if WITH_EDITOR
    // This test uses the real replicated state without changing packaged match rules.
    if (GetWorld()->WorldType != EWorldType::PIE ||
        CVarCIHUDPreview.GetValueOnGameThread() == 0 ||
        !GetWorld()->GetMapName().EndsWith(TEXT("L_Museum_FinalBase_P01")))
    {
        return;
    }

    ACIGameStateBase* MatchState = GetGameState<ACIGameStateBase>();
    if (!MatchState || MatchState->Phase != ECIMatchPhase::WaitingForPlayers ||
        MatchState->PlayerArray.Num() != 2)
    {
        return;
    }

    ACIPlayerState* Police = Cast<ACIPlayerState>(MatchState->PlayerArray[0]);
    ACIPlayerState* Thief = Cast<ACIPlayerState>(MatchState->PlayerArray[1]);
    if (Police && Thief)
    {
        Police->SetPlayerRole(ECIPlayerRole::Police);
        Thief->SetPlayerRole(ECIPlayerRole::Thief);
        MatchState->SetPhase(ECIMatchPhase::Chasing, 180.0);
    }
#endif
}