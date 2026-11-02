// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Catch_It : ModuleRules
{
	public Catch_It(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"Niagara",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "SlateCore" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "UMGEditor", "KismetCompiler" });
		}

		PublicIncludePaths.AddRange(new string[] {
			"Catch_It",
			"Catch_It/Variant_Strategy",
			"Catch_It/Variant_Strategy/UI",
			"Catch_It/Variant_TwinStick",
			"Catch_It/Variant_TwinStick/AI",
			"Catch_It/Variant_TwinStick/Gameplay",
			"Catch_It/Variant_TwinStick/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
