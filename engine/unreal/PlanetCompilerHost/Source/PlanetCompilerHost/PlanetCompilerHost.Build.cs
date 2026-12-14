using UnrealBuildTool;
using System.IO;
using System;
using System.Security.Cryptography;

public class PlanetCompilerHost : ModuleRules
{
    public PlanetCompilerHost(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bEnableExceptions = true;
        FPSemantics = FPSemanticsMode.Precise;
        bUseUnity = false;
        string Repository = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../.."));
        string CoreRepository = Environment.GetEnvironmentVariable("PLANET_CORE_ROOT") ?? Repository;
        PrivateIncludePaths.Add(Path.Combine(CoreRepository, "core/include"));
        string CoreLibrary = Path.Combine(CoreRepository, "build/core-release/libplanet_core.a");
        PublicAdditionalLibraries.Add(CoreLibrary);
        ExternalDependencies.Add(CoreLibrary);
        // UBT can otherwise retain an already linked module after only the
        // external archive changes. Bind its compile environment to those bytes.
        if (File.Exists(CoreLibrary))
        {
            string CoreDigest = Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(CoreLibrary)));
            PrivateDefinitions.Add("PLANET_CORE_ARCHIVE_SHA256=\"" + CoreDigest + "\"");
        }
        // The core's world master codec deflates its layers; link Unreal's bundled zlib.
        AddEngineThirdPartyPrivateStaticDependencies(Target, "zlib");
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "Json", "ToolsetRegistry", "UnrealEd", "ProceduralMeshComponent", "PhysicsCore", "Chaos", "Slate", "SlateCore", "RenderCore", "RHI", "PlanetCompilerShaders", "GeometryFramework", "GeometryCore" });
    }
}
