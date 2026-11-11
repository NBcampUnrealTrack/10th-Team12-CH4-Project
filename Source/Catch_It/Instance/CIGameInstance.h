// CIGameInstance.h

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "CIGameInstance.generated.h"

UCLASS()
class CATCH_IT_API UCIGameInstance : public UGameInstance
{
    GENERATED_BODY()

public:
    // 접속 확인 전, 접속 요청 플레이어 목록 업데이트 함수.
    void InitializeMatchEntry(const TArray<int32>& PlayerIds);
    // 접속 확인 전, 플레이어 목록 초기화 함수.
    void ResetMatchEntry();
    // 접속 요청 플레이어 목록에 해당 플레이어가 있는지 확인하는 함수.
    bool IsExpectedMatchPlayer(int32 PlayerId) const;
    // 접속 완료 플레이어 목록에 해당 플레이어가 있는지 확인하는 함수.
    bool HasPlayerEnteredMatch(int32 PlayerId) const;
    // 접속 완료된 플레이어를 접속 완료 플레이어 목록에 추가하는 함수.
    bool MarkPlayerEnteredMatch(int32 PlayerId);
    // 게임 종료한 플레이어를 목록에서 제거하는 함수.
    void RemoveMatchParticipant(int32 PlayerId);
    // 모든 플레이어가 접속 완료됐는지 확인하는 함수.
    bool HaveAllPlayersEnteredMatch() const;

    // 접속 요청한 플레이어 수를 반환하는 Getter함수.
    int32 GetExpectedMatchPlayerCount() const { return ExpectedMatchPlayerIds.Num(); }
    // 접속 완료한 플레이어 수를 반환하는 Getter함수.
    int32 GetEnteredMatchPlayerCount() const { return EnteredMatchPlayerIds.Num(); }

private:
    // 게임을 시작할 World가 유효한지 확인하는 함수.
    // GameInstance를 관리할 서버인지 확인하는 함수.
    bool CanManageMatchEntry() const;

    // 맵이 바뀌어도 유지되는 참가자 ID. 다른 클라이언트로 복제하지 않는다.
    TSet<int32> ExpectedMatchPlayerIds;
    TSet<int32> EnteredMatchPlayerIds;
};