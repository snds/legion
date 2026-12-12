using UnrealBuildTool;

// Global compute shaders for the World Engine. Loads at PostConfigInit so the shader
// directory mapping (/PlanetCore -> engine/core/shaders) exists before shaders compile.
public class PlanetCompilerShaders : ModuleRules
{
    public PlanetCompilerShaders(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        PublicDependencyModuleNames.AddRange(new[] { "Core" });
        PrivateDependencyModuleNames.AddRange(new[] { "CoreUObject", "Projects", "RenderCore", "RHI" });
    }
}
