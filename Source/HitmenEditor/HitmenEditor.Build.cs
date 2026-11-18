// Hitmen — editor-only module: content builders and graph tools callable from editor Python

using UnrealBuildTool;

public class HitmenEditor : ModuleRules
{
	public HitmenEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"Hitmen",
			"HitmenUncooked"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"UnrealEd",
			"AIModule",
			"NavigationSystem",
			"UMG",
			"UMGEditor",
			"AIGraph",
			"BehaviorTreeEditor",
			"AssetTools",
			"AssetRegistry",
			"GameplayTasks",
			// Anim graph tools (HitmenAnimGraphTools)
			"AnimGraph",
			"AnimGraphRuntime",
			"BlueprintGraph",
			"Kismet",
			"SlateCore",
			"Slate",
			// Terrain tiles (HitmenContentTools::BuildHeightfieldMesh)
			"MeshDescription",
			"StaticMeshDescription",
			// LD tab and PCG graphs (HitmenLDTools, HitmenEditorModule)
			"PCG",
			"ToolMenus",
			"PythonScriptPlugin",
			"WorkspaceMenuStructure",
			"InputCore"
		});
	}
}
