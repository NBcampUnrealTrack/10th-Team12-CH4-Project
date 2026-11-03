#include "GameMode/CIGameModeBase.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"


ACIGameModeBase::ACIGameModeBase()
{
	//GameModeBase의 멤버 변수들 설정. 이것들을 통해 gamemode가 시작될 때 gamestate 스폰, 플레이어가 접속할 때마다 playerstate 스폰.
	//StaticClass() : 클래스의 정보를 담은 객체 반환.
	GameStateClass = ACIGameStateBase::StaticClass(); 
	PlayerStateClass = ACIPlayerState::StaticClass();
}