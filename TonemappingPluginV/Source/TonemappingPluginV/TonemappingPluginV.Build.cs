using UnrealBuildTool;

public class TonemappingPluginV : ModuleRules
{
	public TonemappingPluginV(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "Projects" });
	}
}
