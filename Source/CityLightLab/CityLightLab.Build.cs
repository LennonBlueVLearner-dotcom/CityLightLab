using UnrealBuildTool;

public class CityLightLab : ModuleRules
{
    public CityLightLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "CityLight" });
    }
}
