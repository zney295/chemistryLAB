using UnrealBuildTool;
public class ChemistryLabUE5EditorTarget : TargetRules
{
    public ChemistryLabUE5EditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        CppStandard = CppStandardVersion.Cpp20;
        ExtraModuleNames.Add("ChemistryLabUE5");
    }
}
