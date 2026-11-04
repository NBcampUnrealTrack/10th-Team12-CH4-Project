#pragma once
#include "CoreMinimal.h"
class UWidgetTree;
class UTextBlock;
class UBorder;
namespace CatchLobbyLayout
{
    inline const FLinearColor White(.89f,.93f,.98f,1);
    inline const FLinearColor Muted(.43f,.53f,.64f,1);
    inline const FLinearColor Cyan(.02f,.78f,.94f,1);
    inline const FLinearColor Gold(.95f,.58f,.16f,1);
    UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const TCHAR* Text, int32 Size, FLinearColor Color);
    void StylePanel(UBorder* Panel, FLinearColor Fill, FLinearColor Outline, float Radius);
    void Build(UWidgetTree* Tree);
}
