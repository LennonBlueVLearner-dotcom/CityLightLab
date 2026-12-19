using UnrealBuildTool;
public class CityLightLabEditorTarget : TargetRules
{
    public CityLightLabEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("CityLightLab");
    }
}
