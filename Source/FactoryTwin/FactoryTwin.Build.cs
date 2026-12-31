// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class FactoryTwin : ModuleRules
{
	public FactoryTwin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"Sockets",
			"Networking",
			"Json",
			"JsonUtilities",
			"HTTP",
			"Slate",
			"SlateCore",
			"RenderCore",
			"RHI",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });
	}
}
