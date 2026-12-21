using UnrealBuildTool;

public class SolidCore1 : ModuleRules
{
	public SolidCore1(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);
		PrivateIncludePaths.Add(ModuleDirectory);
		PrivateIncludePaths.Add(ModuleDirectory + "/Player");
		PrivateIncludePaths.Add(ModuleDirectory + "/Sight");
		PrivateIncludePaths.Add(ModuleDirectory + "/Character");
		PrivateIncludePaths.Add(ModuleDirectory + "/CharacterEditor");
		PrivateIncludePaths.Add(ModuleDirectory + "/Game");
		PrivateIncludePaths.Add(ModuleDirectory + "/Content");
		PrivateIncludePaths.Add(ModuleDirectory + "/Terrain");
		PrivateIncludePaths.Add(ModuleDirectory + "/Fog");
		PrivateIncludePaths.Add(ModuleDirectory + "/Company");
		PrivateIncludePaths.Add(ModuleDirectory + "/BattlePlans");
		PrivateIncludePaths.Add(ModuleDirectory + "/Combat");
		PrivateIncludePaths.Add(ModuleDirectory + "/Vegetation");
		PrivateIncludePaths.Add(ModuleDirectory + "/Towns");
		PrivateIncludePaths.Add(ModuleDirectory + "/Strongholds");
		PrivateIncludePaths.Add(ModuleDirectory + "/Lairs");
		PrivateIncludePaths.Add(ModuleDirectory + "/Monster");
		PrivateIncludePaths.Add(ModuleDirectory + "/HUD");
		PrivateIncludePaths.Add(ModuleDirectory + "/UI");
		PrivateIncludePaths.Add(ModuleDirectory + "/Menus");
		PrivateIncludePaths.Add(ModuleDirectory + "/Autoplay");
		PrivateIncludePaths.Add(ModuleDirectory + "/Journal");
		PrivateIncludePaths.Add(ModuleDirectory + "/Inventory");
		PrivateIncludePaths.Add(ModuleDirectory + "/Crafting");
		PrivateIncludePaths.Add(ModuleDirectory + "/Events");
		PrivateIncludePaths.Add(ModuleDirectory + "/Tests");

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"MeshDescription",
			"StaticMeshDescription",
			"SkeletalMeshDescription"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AssetRegistry",
			"HTTP",
			"RenderCore",
			"RHI",
			"Slate",
			"SlateCore",
			"UMG"
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
			PrivateDependencyModuleNames.Add("IKRig");
			PrivateDependencyModuleNames.Add("IKRigEditor");
			PrivateDependencyModuleNames.Add("AnimationBlueprintLibrary");
		}
	}
}
