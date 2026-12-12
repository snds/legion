using UnrealBuildTool;

public class PlanetCompilerHostTarget : TargetRules
{
    public PlanetCompilerHostTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        CppStandard = CppStandardVersion.Cpp20;
        ExtraModuleNames.Add("PlanetCompilerHost");
        ExtraModuleNames.Add("PlanetCompilerShaders");
    }
}
