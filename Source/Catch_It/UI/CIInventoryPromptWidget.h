#pragma once

#include "Blueprint/UserWidget.h"
#include "CIInventoryPromptWidget.generated.h"

class UTextBlock;
class UImage;
class UTexture2D;

// 획득이나 수색 결과를 잠깐 보여줌. 이동이나 키 입력은 막지 않음
UCLASS()
class CATCH_IT_API UCIInventoryPromptWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    // 열쇠 아이콘을 넘기면 획득 안내로, 없으면 글씨만 있는 안내로 표시함
    void ShowNotice(const FText& Message, UTexture2D* KeyIcon = nullptr);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MessageText;
    UPROPERTY(Transient)
    TObjectPtr<UImage> NoticeIcon;
};
