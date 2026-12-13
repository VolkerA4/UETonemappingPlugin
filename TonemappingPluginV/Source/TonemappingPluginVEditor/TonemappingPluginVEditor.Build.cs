using UnrealBuildTool;

public class TonemappingPluginVEditor : ModuleRules
{
	public TonemappingPluginVEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "DeveloperSettings" });
		PrivateDependencyModuleNames.AddRange(new string[] { "TonemappingPluginV" });
	}
}
