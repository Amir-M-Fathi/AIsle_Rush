// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Aisle_Rush : ModuleRules
{
	public Aisle_Rush(ReadOnlyTargetRules Target) : base(Target)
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
			"Slate",
			"SlateCore",
			"Sockets",
			"Networking"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"Aisle_Rush",
			"Aisle_Rush/Variant_Horror",
			"Aisle_Rush/Variant_Horror/UI",
			"Aisle_Rush/Variant_Shooter",
			"Aisle_Rush/Variant_Shooter/AI",
			"Aisle_Rush/Variant_Shooter/UI",
			"Aisle_Rush/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
