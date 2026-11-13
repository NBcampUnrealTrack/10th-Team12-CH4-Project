#include "UI/CIFootstepSubsystem.h"
#include "UI/CIGameAudio.h"
#include "UI/CatchMainMenuWidget.h"
#include "Catch_ItCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "State/CIGameStateBase.h"
#include "State/CIPlayerState.h"

void UCIFootstepSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    // 맵에 들어올 때 저장해 둔 사운드 설정을 적용함
    if (InWorld.GetNetMode() != NM_DedicatedServer)
        UCatchMainMenuWidget::ApplySavedAudioSettings(this);
}

bool UCIFootstepSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    // 에디터에서 맵을 편집하는 동안에는 동작하지 않음. 실제 플레이와 PIE만 사용함
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UCIFootstepSubsystem::IsTickable() const
{
    return !IsTemplate() && GetWorld() && GetWorld()->HasBegunPlay() && GetWorld()->GetNetMode() != NM_DedicatedServer;
}

TStatId UCIFootstepSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UCIFootstepSubsystem, STATGROUP_Tickables);
}

void UCIFootstepSubsystem::Deinitialize()
{
    Steps.Reset();
    Super::Deinitialize();
}

void UCIFootstepSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_DedicatedServer) return;
    const ACIGameStateBase* State = World->GetGameState<ACIGameStateBase>();
    const bool bPlaying = State && (State->Phase == ECIMatchPhase::Hiding ||
        State->Phase == ECIMatchPhase::PreChase || State->Phase == ECIMatchPhase::Chasing);
    if (!bPlaying)
    {
        // 로비/대기/결과 화면에서는 소리와 이동 누적을 모두 멈춤
        Steps.Reset();
        return;
    }
    // 퇴장하거나 파괴된 캐릭터의 이동 기록을 정리함
    for (auto It = Steps.CreateIterator(); It; ++It)
        if (!It.Key().IsValid()) It.RemoveCurrent();

    const double Now = World->GetTimeSeconds();
    // 내 캐릭터와 복제된 상대 캐릭터를 모두 확인함. 발소리용 RPC는 따로 보내지 않음
    for (TActorIterator<ACatch_ItCharacter> It(World); It; ++It)
    {
        ACatch_ItCharacter* Character = *It;
        FStepState& Step = Steps.FindOrAdd(Character);
        const FVector Location = Character->GetActorLocation();
        if (!Step.bInitialized)
        {
            // 첫 확인에서는 기준 위치만 저장해서 스폰 위치까지 걸은 것으로 세지 않음
            Step.PreviousLocation = Location;
            Step.bInitialized = true;
            continue;
        }
        const float Distance = FVector::Dist2D(Location, Step.PreviousLocation);
        const float HeightChange = FMath::Abs(Location.Z - Step.PreviousLocation.Z);
        Step.PreviousLocation = Location;
        const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
        const ACIPlayerState* Player = Character->GetPlayerState<ACIPlayerState>();
        const float Speed = Character->GetVelocity().Size2D();
        const bool bHasRole = Player && (Player->PlayerRole == ECIPlayerRole::Police || Player->PlayerRole == ECIPlayerRole::Thief);
        // 키를 누르는지만 보지 않고 실제 지상 이동만 확인함. 은신/공중 이동/벽에 비비기는 소리 안 냄
        if (!bHasRole || !Movement || !Movement->IsMovingOnGround() || !Character->GetActorEnableCollision() ||
            Speed < 35.f || Distance < .25f || DeltaTime <= 0.f || DeltaTime > .25f)
        {
            Step.Travel = 0.f;
            Step.bFirstStep = true;
            continue;
        }
        // 벽 넘기/스폰 위치 보정처럼 한 번에 크게 옮겨진 거리는 걸음으로 세지 않음
        if (Distance > FMath::Max(100.f, Speed * DeltaTime * 2.f) || HeightChange > 60.f)
        {
            Step.Travel = 0.f;
            Step.bFirstStep = true;
            Step.LastStepTime = Now;
            continue;
        }
        Step.Travel += Distance;
        // 출발할 때는 75cm, 이후에는 160cm마다 재생함. 최소 0.24초 간격도 둠
        const float Stride = Step.bFirstStep ? 75.f : 160.f;
        if (Step.Travel < Stride || Now - Step.LastStepTime < .24) continue;
        Step.Travel = 0.f;
        Step.bFirstStep = false;
        Step.LastStepTime = Now;
        // 연속으로 같은 샘플이 나오지 않게 고르고 음높이를 조금씩 바꿈
        Step.PreviousSample = Step.PreviousSample == INDEX_NONE ? FMath::RandRange(0, 2)
            : (Step.PreviousSample + 1 + FMath::RandRange(0, 1)) % 3;
        UCIGameAudio::PlayFootstepAtLocation(Character, Location, Step.PreviousSample, FMath::FRandRange(.96f, 1.04f));
    }
}
