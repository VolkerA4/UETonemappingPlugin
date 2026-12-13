using UnrealBuildTool;

public class CombineLUTsOverride : ModuleRules
{
	public CombineLUTsOverride(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "Projects" });
	}
}
