using UnrealBuildTool;

// Import only: file readers, looks, the import factory and the preview command.
public class LegionVolumesEditor : ModuleRules
{
    public LegionVolumesEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "Json", "LegionVolumes", "UnrealEd" });
        PrivateDependencyModuleNames.AddRange(new[] { "AssetRegistry", "Projects", "RenderCore", "RHI", "Slate", "SlateCore" });
    }
}
