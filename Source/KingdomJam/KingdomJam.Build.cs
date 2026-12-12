// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class KingdomJam : ModuleRules
{
	public KingdomJam(ReadOnlyTargetRules Target) : base(Target)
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

		PrivateDependencyModuleNames.AddRange(new[] { "SlateCore", "Niagara" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] {
				"UnrealEd", "AssetRegistry", "AnimGraph", "AnimGraphRuntime", "BlueprintGraph"
			});
		}

		PublicIncludePaths.AddRange(new string[] {
			"KingdomJam",
			"KingdomJam/Variant_Platforming",
			"KingdomJam/Variant_Platforming/Animation",
			"KingdomJam/Variant_Combat",
			"KingdomJam/Variant_Combat/AI",
			"KingdomJam/Variant_Combat/Animation",
			"KingdomJam/Variant_Combat/Gameplay",
			"KingdomJam/Variant_Combat/Interfaces",
			"KingdomJam/Variant_Combat/UI",
			"KingdomJam/Variant_SideScrolling",
			"KingdomJam/Variant_SideScrolling/AI",
			"KingdomJam/Variant_SideScrolling/Gameplay",
			"KingdomJam/Variant_SideScrolling/Interfaces",
			"KingdomJam/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
