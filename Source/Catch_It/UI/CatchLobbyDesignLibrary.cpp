#include "UI/CatchLobbyDesignLibrary.h"
#if WITH_EDITOR
#include "UI/CatchLobbyWidget.h"
#include "UI/CatchLobbyLayout.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#endif
bool UCatchLobbyDesignLibrary::BuildLobbyDesign()
{
#if WITH_EDITOR
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/YunHongIn/UI/WBP_Lobby.WBP_Lobby"));
    if(!BP || !BP->WidgetTree || BP->WidgetTree->RootWidget) return false;
    BP->Modify();BP->ParentClass=UCatchLobbyWidget::StaticClass();
    CatchLobbyLayout::Build(BP->WidgetTree);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FCompilerResultsLog Results;
    FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::None,&Results);
    BP->MarkPackageDirty();
    return Results.NumErrors==0;
#else
    return false;
#endif
}
