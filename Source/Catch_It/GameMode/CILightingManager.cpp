#include "GameMode/CILightingManager.h"
#include "State/CIGameStateBase.h"
#include "Components/LightComponentBase.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Engine/World.h"

ACILightingManager::ACILightingManager()
{
	PrimaryActorTick.bCanEverTick = false;

}

void ACILightingManager::BeginPlay()
{
	Super::BeginPlay();
	
	// 태그가 붙은 액터 찾기
	TArray<AActor*> TaggedActors; // 액터 배열
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), LevelLightTag, TaggedActors);

	// 각 액터에 붙은 라이트 컴포넌트를 목록에 저장
	for (AActor* Actor : TaggedActors)
	{
		TArray<ULightComponentBase*> LightComponents; // 라이트 컴포넌트 배열
		Actor->GetComponents<ULightComponentBase>(LightComponents);

		for (ULightComponentBase* Light : LightComponents)
		{
			LevelLights.Add(Light);
		}

	}

	TryBindToGameState(); // 단계 변경 이벤트 구독
}

void ACILightingManager::TryBindToGameState()
{
	ACIGameStateBase* CIGameState = GetWorld()->GetGameState<ACIGameStateBase>();
	if (!CIGameState) // 클라이언트에서 GameState가 아직 도착 안 했으면 0.2초 뒤 재시도
	{
		GetWorldTimerManager().SetTimer(BindRetryTimerHandle, this, &ACILightingManager::TryBindToGameState, 0.2f, false);
		return;
	}

	CIGameState->OnPhaseChanged.AddUniqueDynamic(this, &ACILightingManager::HandlePhaseChanged); // GameState의 단계 변경 델리게이트에 내 함수 등록

	HandlePhaseChanged(CIGameState->Phase); // 등록 시점의 현재 단계 반영
}

void ACILightingManager::HandlePhaseChanged(ECIMatchPhase NewPhase)
{
	// 추격 직전 대기(25초 시점)부터 추격 끝까지 꺼둠
	const bool bLightsOff = (NewPhase == ECIMatchPhase::PreChase || NewPhase == ECIMatchPhase::Chasing);
	SetLevelLightsEnabled(!bLightsOff);
}

void ACILightingManager::SetLevelLightsEnabled(bool bEnabled)
{
	for (ULightComponentBase* Light : LevelLights)
	{
		if (IsValid(Light)) // 라이트가 제거됐을 수 있으니 확인
		{
			Light->SetVisibility(bEnabled);
		}
	}
}

