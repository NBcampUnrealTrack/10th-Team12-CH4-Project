//게임에서 쓸 단계, 역할 이넘
#pragma once 

#include "CoreMinimal.h"
#include "CITypes.generated.h"


//게임 진행 단계
UENUM(BlueprintType)
enum class ECIMatchPhase : uint8
{
	WaitingForPlayers, // 접속 대기
	Countdown, //시작 전 카운트다운
	Hiding, // 도둑만 움직이는 시간
	Chasing, // 경찰 투입 ~ 게임 종료까지
	RoundEnd, // 라운드 결과 표시 
	MatchEnd // 전체 게임 종료
};

// 플레이어 역할
UENUM(BlueprintType)
enum class ECIPlayerRole : uint8
{
	None,
	Police,
	Thief
};