using UnrealBuildTool;
public class CityLightLabTarget : TargetRules
{
    public CityLightLabTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("CityLightLab");
    }
}
