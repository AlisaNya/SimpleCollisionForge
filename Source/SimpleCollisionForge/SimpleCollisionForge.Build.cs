// Copyright 2026 UnrealEssence. All Rights Reserved.

using UnrealBuildTool;

public class SimpleCollisionForge : ModuleRules
{
	public SimpleCollisionForge(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"InputCore",
			"UnrealEd",
			"EditorFramework",
			"InteractiveToolsFramework",
			"ToolMenus",
			"ContentBrowser",
			"AssetRegistry",
			"AssetTools",
			"PropertyEditor",
			"MeshDescription",
			"StaticMeshDescription"
		});
	}
}
