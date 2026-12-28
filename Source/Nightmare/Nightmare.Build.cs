// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Nightmare : ModuleRules
{
	public Nightmare(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore",
			"AssetRegistry",
			"OnlineSubsystem",
			"OnlineSubsystemUtils"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// NightmarePerfSubsystem: GRHIAdapterName (RHI) and
			// FShaderPipelineCache (RenderCore) for the loading gate.
			"RHI",
			"RenderCore",
			"PhysicsCore",
			// Multiplayer menu copy-code button: FPlatformApplicationMisc::ClipboardCopy.
			"ApplicationCore"
		});

		// Ensure Source/Nightmare is visible to files under Tests/.
		PrivateIncludePaths.Add(ModuleDirectory);
	}
}
