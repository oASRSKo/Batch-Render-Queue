using UnrealBuildTool;

public class BatchRenderQueue : ModuleRules
{
	public BatchRenderQueue(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Slate",
			"SlateCore",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UnrealEd",
			"EditorStyle",
			"ToolMenus",
			"InputCore",
			"AssetRegistry",
			"ContentBrowser",
			"DesktopPlatform",
			"LevelSequence",
			"MovieRenderPipelineCore",
			"MovieRenderPipelineEditor",
		});
	}
}
