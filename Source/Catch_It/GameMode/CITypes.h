//게임에서 쓸 단계, 역할 이넘
#pragma once 

#include "CoreMinimal.h"
#include "CITypes.generated.h"

class APlayerState;


//게임 진행 단계
UENUM(BlueprintType)
enum class ECIMatchPhase : uint8
{
	WaitingForPlayers, // 접속 대기
	Countdown, //시작 전 카운트다운
	Hiding, // 도둑만 움직이는 시간
	PreChase, // 경찰 시야 차단
	Chasing, // 경찰 투입 ~ 게임 종료까지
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

//매치 종료 이유
UENUM(BlueprintType)
enum class ECIMatchEndReason : uint8
{
	None,
	Arrested,
	Escaped,
	TimeOver,
	Disconnected,
	Forfeited,
    FoundInHiding // 은신 가구에서 발각됨. 기존 종료 사유의 숫자는 그대로 둠
};

// 도둑 한 명의 현재 상태
UENUM(BlueprintType)
enum class ECIThiefStatus : uint8
{
	Active,   // 활동 중
	Arrested, // 체포됨
	Escaped   // 탈출함
};

// 도둑 한 명의 정보 (GameState의 도둑 목록에 저장, 복제됨)
USTRUCT(BlueprintType)
struct FCIThiefState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<APlayerState> PlayerState = nullptr; // 어느 플레이어인지

	UPROPERTY(BlueprintReadOnly)
	int32 HitCount = 0; // 맞은 횟수

	UPROPERTY(BlueprintReadOnly)
	ECIThiefStatus Status = ECIThiefStatus::Active; // 현재 상태
};