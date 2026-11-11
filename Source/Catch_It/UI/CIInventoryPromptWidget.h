#pragma once

#include "Blueprint/UserWidget.h"
#include "CIInventoryPromptWidget.generated.h"

class UTextBlock;

// 이미 가진 아이템이라는 짧은 안내만 띄움. 입력은 받지 않음
UCLASS()
class CATCH_IT_API UCIInventoryPromptWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void ShowNotice(const FText& Message);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> MessageText;
};
