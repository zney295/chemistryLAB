using UnrealBuildTool;
public class ChemistryLabUE5Target : TargetRules
{
    public ChemistryLabUE5Target(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        CppStandard = CppStandardVersion.Cpp20;
        ExtraModuleNames.Add("ChemistryLabUE5");
    }
}
