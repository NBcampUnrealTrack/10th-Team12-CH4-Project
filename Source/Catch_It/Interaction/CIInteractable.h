#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CIInteractable.generated.h"


// F키로 상호작용할 수 있는 모든 대상이 공통으로 구현하는 인터페이스
 

 // 언리얼 리플렉션 시스템용 껍데기 클래스
UINTERFACE(MinimalAPI, BlueprintType)
class UCIInteractable : public UInterface
{

	GENERATED_BODY()

};

// 인터페이스 본체
class ICIInteractable
{
	GENERATED_BODY()

public:
	// 대상이 상호작용 가능한 상태인가?
	virtual bool CanInteract(AActor* Interactor) const { return false; }

	// 실제 상호작용 실행. 서버에서만 호출
	virtual void Interact(AActor* Interactor) {}

};

