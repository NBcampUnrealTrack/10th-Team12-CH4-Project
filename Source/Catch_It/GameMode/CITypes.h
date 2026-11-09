//게임에서 쓸 단계, 역할 이넘
#pragma once 

#include "CoreMinimal.h"
#include "CITypes.generated.h"


//게임 진행 단계
UENUM(BlueprintType)
enum class ECIMatchPhase : uint8
{
	Countdown,			// 본 게임 시작 카운트다운
	WaitingForPlayers,	// 본 게임 접속 확인
	Hiding,				// 본 게임 준비 단계
	Chasing,			// 본 게임 진행 단계
	MatchEnd			// 전체 게임 종료
};

// 플레이어 역할
UENUM(BlueprintType)
enum class ECIPlayerRole : uint8
{
	None,
	Police,
	Thief
};

//매치 종료 이유
UENUM(BlueprintType)
enum class ECIMatchEndReason : uint8
{
	None,
	Arrested,
	Escaped,
	TimeOver,
	Disconnected,
	Forfeited
};