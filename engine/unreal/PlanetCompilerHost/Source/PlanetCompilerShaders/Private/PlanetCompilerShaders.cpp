#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

class FPlanetCompilerShadersModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        // The shaders live in the portable core (engine/core/shaders), next to the C++ they
        // mirror, so CI can check them without Unreal.
        const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("../../core/shaders")));
        AddShaderSourceDirectoryMapping(TEXT("/PlanetCore"), Dir);
    }
};

IMPLEMENT_MODULE(FPlanetCompilerShadersModule, PlanetCompilerShaders);
