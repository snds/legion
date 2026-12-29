using UnrealBuildTool;

// The part a finished game needs: the asset and the actor. Loads at PostConfigInit so the shader
// directory mapping (/LegionVolumes -> Shaders) exists before any material compiles.
public class LegionVolumes : ModuleRules
{
    public LegionVolumes(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "Projects", "RenderCore" });
    }
}
