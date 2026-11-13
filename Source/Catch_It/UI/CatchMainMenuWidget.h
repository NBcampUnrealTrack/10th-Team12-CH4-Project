#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CatchMainMenuWidget.generated.h"

class UAudioComponent;

// 방 생성 요청 시 방 이름을 전달하는 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FServerConnectionRequested,
    const FString&,
    ServerAddress
);

/**
 * WBP_MainMenu의 부모 클래스
 * 버튼 이벤트, 페이지 전환, 방 이름 검사, 사운드 설정을 담당
 */
UCLASS(Blueprintable)
class CATCH_IT_API UCatchMainMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // 네트워크 담당 코드에서 연결할 방 생성 이벤트
    UPROPERTY(BlueprintAssignable, Category = "Catch It|Network")
    FServerConnectionRequested OnServerConnectionRequested;

    // 지정한 번호의 메뉴 페이지를 표시함
    UFUNCTION(BlueprintCallable, Category = "Catch It|Menu")
    void ShowMenuPage(int32 Page);

    // 게임시작 화면에 안내 메시지를 표시함
    UFUNCTION(BlueprintCallable, Category = "Catch It|Menu")
    void SetSessionStatus(const FText& Message);

    // 저장된 음량 설정을 현재 월드의 오디오 디바이스에 적용함
    UFUNCTION(BlueprintCallable, Category = "Catch It|Audio")
    static void ApplySavedAudioSettings(UObject* WorldContextObject);

    // 현재 표시 중인 페이지 번호를 반환함
    UFUNCTION(BlueprintPure, Category = "Catch It|Menu")
    int32 GetMenuPage() const
    {
        return CurrentPage;
    }

protected:
    // 위젯 생성 시 버튼 연결과 설정 초기화를 함
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    // 위젯에 전달된 키보드 입력을 처리함
    virtual FReply NativeOnKeyDown(
        const FGeometry& Geometry,
        const FKeyEvent& Event
    ) override;

private:
    // 메뉴 안에서 페이지를 바꿔도 같은 음악을 유지함. 위젯 종료 시 재생도 정리함
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> MenuMusic;

    // 설정창을 따로 띄워서 ESC 메뉴와 같은 설정을 쓰게 함
    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> SettingsOverlay;

    // 현재 메뉴 페이지 번호
    int32 CurrentPage = 0;
    // 전체 음량. 0은 무음, 1은 최대 음량
    float MasterVolume = 0.8f;
    // 음소거 여부
    bool bMuted = false;
    // 음량 설정 저장, 실제 음량 적용, 화면 표시 갱신
    void RefreshAudio();

    // 기본 메뉴 버튼
    UFUNCTION()
    void Play();
    UFUNCTION()
    void Rules();
    UFUNCTION()
    void Options();
    UFUNCTION()
    void Credits();
    UFUNCTION()
    void QuitPrompt();

    // 이전 메뉴로 돌아가기
    UFUNCTION()
    void Back();
    // 방 이름 검사 후 방 생성 요청
    UFUNCTION()
    void Connection();
    // 종료 확인 후 게임 종료
    UFUNCTION()
    void QuitConfirmed();
    // 음량 슬라이더 변경 처리
    UFUNCTION()
    void VolumeChanged(float Value);
    // 음소거 체크박스 변경 처리
    UFUNCTION()
    void MuteChanged(bool Value);
    // 테스트 효과음 재생
    UFUNCTION()
    void PreviewSound();
};