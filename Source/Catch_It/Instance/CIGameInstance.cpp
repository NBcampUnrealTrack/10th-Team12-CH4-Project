// CIGameInstance.cpp


#include "Instance/CIGameInstance.h"
#include "Engine/World.h"

bool UCIGameInstance::CanManageMatchEntry() const
{
    const UWorld* World = GetWorld();

    // 게임을 시작할 World가 유효한지 확인.
    // 함수가 실행되는 곳이 서버인지 확인.
    return World && World->GetNetMode() != NM_Client;
}

void UCIGameInstance::InitializeMatchEntry(const TArray<int32>& PlayerIds)
{
    // 게임을 시작할 World가 유효하지 않거나 함수가 실행되는 곳이 서버가 아닐 경우, 함수를 종료.
    if (!CanManageMatchEntry())
    {
        return;
    }

    // 접속 확인 절차 전에 초기화 함수 실행.
    ResetMatchEntry();
    for (int32 PlayerId : PlayerIds)
    {
        // 인자 값으로 받은 접속 요청 플레이어 목록을 GameInstance에 저장.
        ExpectedMatchPlayerIds.Add(PlayerId);
    }
    UE_LOG(LogTemp, Display, TEXT("[MatchEntry] GameInstance stored %d lobby participants."),
        ExpectedMatchPlayerIds.Num());
}

void UCIGameInstance::ResetMatchEntry()
{
    // 게임을 시작할 World가 유효하지 않거나 함수가 실행되는 곳이 서버가 아닐 경우, 함수를 종료.
    if (!CanManageMatchEntry())
    {
        return;
    }

    // 접속 요청 플레이어 목록을 초기화.
    ExpectedMatchPlayerIds.Empty();
    // 접속 완료 플레이어 목록을 초기화.
    EnteredMatchPlayerIds.Empty();
}

bool UCIGameInstance::IsExpectedMatchPlayer(int32 PlayerId) const
{
    // 인자 값으로 받은 PlayerId가 접속 요청 플레이어 목록에 있는지 확인.
    return ExpectedMatchPlayerIds.Contains(PlayerId);
}

bool UCIGameInstance::HasPlayerEnteredMatch(int32 PlayerId) const
{
    // 인자 값으로 받은 PlayerId가 접속 완료 플레이어 목록에 있는지 확인.
    return EnteredMatchPlayerIds.Contains(PlayerId);
}

bool UCIGameInstance::MarkPlayerEnteredMatch(int32 PlayerId)
{
    // 중복 알림이나 명단에 없는 플레이어는 완료 인원에 추가하지 않는다.
    if (!CanManageMatchEntry() || !IsExpectedMatchPlayer(PlayerId) || HasPlayerEnteredMatch(PlayerId))
    {
        return false;
    }

    // 접속 완료된 플레이어를 접속 완료 플레이어 목록에 추가.
    EnteredMatchPlayerIds.Add(PlayerId);
    return true;
}

void UCIGameInstance::RemoveMatchParticipant(int32 PlayerId)
{
    if (!CanManageMatchEntry())
    {
        return;
    }

    // 퇴장한 플레이어를 접속 요청 플레이어 목록에서 제거.
    ExpectedMatchPlayerIds.Remove(PlayerId);
    // 퇴장한 플레이어를 접속 완료 플레이어 목록에서 제거.
    EnteredMatchPlayerIds.Remove(PlayerId);
}

bool UCIGameInstance::HaveAllPlayersEnteredMatch() const
{
    // 모든 플레이어가 접속 완료 했을 때, True 값을 반환.
    return ExpectedMatchPlayerIds.Num() > 0 &&
        EnteredMatchPlayerIds.Num() == ExpectedMatchPlayerIds.Num();
}