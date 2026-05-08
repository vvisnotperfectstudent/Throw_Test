// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class TEST3 : ModuleRules
{
	public TEST3(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"TEST3",
			"TEST3/Variant_Platforming",
			"TEST3/Variant_Platforming/Animation",
			"TEST3/Variant_Combat",
			"TEST3/Variant_Combat/AI",
			"TEST3/Variant_Combat/Animation",
			"TEST3/Variant_Combat/Gameplay",
			"TEST3/Variant_Combat/Interfaces",
			"TEST3/Variant_Combat/UI",
			"TEST3/Variant_SideScrolling",
			"TEST3/Variant_SideScrolling/AI",
			"TEST3/Variant_SideScrolling/Gameplay",
			"TEST3/Variant_SideScrolling/Interfaces",
			"TEST3/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
