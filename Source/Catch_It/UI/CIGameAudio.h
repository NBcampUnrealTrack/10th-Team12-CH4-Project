#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "CIGameAudio.generated.h"

enum class EItemType : uint8;

class UButton;
class UAudioComponent;
class USoundBase;
class USoundAttenuation;

// UI와 월드에서 쓰는 효과음을 한곳에서 관리함
UCLASS()
class CATCH_IT_API UCIGameAudio : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UCIGameAudio();

    // 버튼 스타일에 눌림 소리를 지정함. 이벤트를 추가로 묶지 않아서 중복 재생 안 됨
    static void SetButtonClickSound(UButton* Button);
    // 획득음은 본인 화면에서만 들리는 2D 소리로 재생함
    static void PlayItemAcquired(UObject* Context);
    // 슬롯이 실제 사용으로 비워졌을 때 본인에게만 아이템별 사용음을 들려줌
    static void PlayItemUsed(UObject* Context, EItemType Item);
    // 메뉴 위젯이 재생 컴포넌트를 보관하고, 사라질 때 직접 멈춤
    static UAudioComponent* StartMenuMusic(UObject* Context);
    static void PlayKeyAcquired(UObject* Context);
    // 단계 알림은 위치와 상관없이 본인 화면에서 한 번 재생함
    static void PlayBlackout(UObject* Context);
    static void PlayChaseStarted(UObject* Context);
    // 수색음은 가구 위치에서 재생해서 주변 플레이어에게도 들리게 함
    // 숨기에 성공한 가구 위치에서만 재생함. 은신음은 가까운 주변에만 들림
    static void PlayHideAtLocation(UObject* Context, const FVector& Location);
    static void PlaySearchAtLocation(UObject* Context, const FVector& Location);
    // 문도 수색음과 같은 거리 설정으로 재생함
    static void PlayDoorAtLocation(UObject* Context, const FVector& Location, bool bOpening);
    // 휘두르기는 공격 연출에서, 피격음은 서버가 피해를 확정한 뒤 재생함
    static void PlayBatonSwingAtLocation(UObject* Context, const FVector& Location);
    static void PlayHitAtLocation(UObject* Context, const FVector& Location);
    // SampleIndex는 발소리 종류, Pitch는 이번 걸음의 음높이임
    static void PlayFootstepAtLocation(UObject* Context, const FVector& Location, int32 SampleIndex, float Pitch);

private:
    UPROPERTY()
    TObjectPtr<USoundBase> BatonSwingSound;
    UPROPERTY()
    TObjectPtr<USoundBase> HitCuteSound;
    UPROPERTY()
    TObjectPtr<USoundBase> DrinkUseSound;
    UPROPERTY()
    TObjectPtr<USoundBase> DetectorUseSound;
    UPROPERTY()
    TObjectPtr<USoundBase> TrapUseSound;
    UPROPERTY()
    TObjectPtr<USoundBase> TaserUseSound;

    // 기본 객체가 에셋 참조를 유지해서 패키징에도 포함되게 함
    UPROPERTY()
    TObjectPtr<USoundBase> ClickSound;
    UPROPERTY()
    TObjectPtr<USoundBase> MenuMusicSound;
    UPROPERTY()
    TObjectPtr<USoundBase> BlackoutSound;
    UPROPERTY()
    TObjectPtr<USoundBase> ChaseStartSound;
    UPROPERTY()
    TObjectPtr<USoundBase> ItemSound;
    UPROPERTY()
    TObjectPtr<USoundBase> KeySound;
    UPROPERTY()
    TObjectPtr<USoundBase> SearchSound;
    UPROPERTY()
    TObjectPtr<USoundBase> HideSound;
    UPROPERTY()
    TObjectPtr<USoundAttenuation> HideAttenuation;
    UPROPERTY()
    TObjectPtr<USoundBase> DoorOpenSound;
    UPROPERTY()
    TObjectPtr<USoundBase> DoorCloseSound;
    UPROPERTY()
    TObjectPtr<USoundAttenuation> SearchAttenuation;
    // 세 가지 발소리 에셋을 보관함. 거리 설정은 수색음보다 짧게 따로 사용함
    UPROPERTY()
    TArray<TObjectPtr<USoundBase>> FootstepSounds;
    UPROPERTY()
    TObjectPtr<USoundAttenuation> FootstepAttenuation;
};
