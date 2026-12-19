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
			"ToolMenus",
			"ContentBrowser",
			"PropertyEditor",
			"MeshDescription",
			"StaticMeshDescription"
		});
	}
}
