using UnrealBuildTool;

public class PlanetCompilerHostEditorTarget : TargetRules
{
    public PlanetCompilerHostEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        CppStandard = CppStandardVersion.Cpp20;
        ExtraModuleNames.Add("PlanetCompilerHost");
        ExtraModuleNames.Add("PlanetCompilerShaders");
    }
}
