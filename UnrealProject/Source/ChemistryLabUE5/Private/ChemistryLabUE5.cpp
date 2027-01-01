#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

class FLabModule : public FDefaultGameModuleImpl
{
public:
    void StartupModule() override
    {
        AddShaderSourceDirectoryMapping(TEXT("/Lab"), FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders")));
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FLabModule, ChemistryLabUE5, "ChemistryLabUE5");
