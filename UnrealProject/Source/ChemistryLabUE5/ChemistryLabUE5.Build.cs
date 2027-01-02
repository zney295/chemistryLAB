using UnrealBuildTool;
using System.IO;

public class ChemistryLabUE5 : ModuleRules
{
    public ChemistryLabUE5(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd");
        PublicDependencyModuleNames.AddRange(new[] {"Core","CoreUObject","Engine","ProceduralMeshComponent","InputCore","EnhancedInput","Niagara"});
        PrivateDependencyModuleNames.AddRange(new[] {"RHI","RenderCore","PhysicsCore","Slate","SlateCore","Json","JsonUtilities","MoviePlayer","ApplicationCore"});
        string root = Path.GetFullPath(Path.Combine(ModuleDirectory,"../../../ChemSimCore"));
        PublicDefinitions.Add("LAB_DEMO_BUILD=" + (System.Environment.GetEnvironmentVariable("LAB_DEMO_BUILD")=="1" ? "1" : "0"));
        string lib = Path.Combine(root,"lib","Win64","ChemSimCore.lib");
        string dll = Path.Combine(root,"lib","Win64","ChemSimCore.dll");
        bool enabled = Target.Platform == UnrealTargetPlatform.Win64 && File.Exists(lib);
        PrivateDefinitions.Add("LAB_NATIVE=" + (enabled ? "1" : "0"));
        if (enabled)
        {
            PrivateIncludePaths.Add(Path.Combine(root,"include"));
            PublicAdditionalLibraries.Add(lib);
            if (File.Exists(dll))
                RuntimeDependencies.Add("$(BinaryOutputDir)/ChemSimCore.dll",dll);

        }
        else System.Console.WriteLine("ChemistryLabUE5: simulation disabled, missing " + lib);
    }
}
