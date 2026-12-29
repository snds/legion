#include "PlanetCompilerHost.h"

#include "HAL/IConsoleManager.h"
#include "Logging/LogMacros.h"
#include "PlanetCompilerTools.h"
#include "PlanetTerrainTools.h"
#include "PlanetScaleTools.h"
#include "ToolsetRegistry/UToolsetRegistry.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlanetCompilerHost, Log, All);

namespace
{
void ReportHostStatus()
{
    UE_LOG(LogPlanetCompilerHost, Display,
        TEXT("PlanetCompilerHost ready: bounded portable compiler tools, transient global-history globe and regional catchment inspection."));
}

IConsoleObject* HostStatusCommand=nullptr;
}

void RegisterPlanetDetailGpuCheck();
void UnregisterPlanetDetailGpuCheck();
void RegisterPlanetLitTerrainSpike();
void UnregisterPlanetLitTerrainSpike();
void RegisterPlanetCloudCompareSpike();
void UnregisterPlanetCloudCompareSpike();

void FPlanetCompilerHostModule::StartupModule()
{
    HostStatusCommand=IConsoleManager::Get().RegisterConsoleCommand(
        TEXT("PlanetCompiler.HostStatus"),
        TEXT("Log the native host smoke-test status; does not generate or change a planet."),
        FConsoleCommandDelegate::CreateStatic(&ReportHostStatus));
    UPlanetCompilerTools::InitializeHost();
    UToolsetRegistry::RegisterToolsetClass(UPlanetCompilerTools::StaticClass());
    UPlanetTerrainTools::InitializeHost();
    UToolsetRegistry::RegisterToolsetClass(UPlanetTerrainTools::StaticClass());
    ReportHostStatus();
    UToolsetRegistry::RegisterToolsetClass(UPlanetScaleTools::StaticClass());
    RegisterPlanetDetailGpuCheck();
    RegisterPlanetLitTerrainSpike();
    RegisterPlanetCloudCompareSpike();
}

void FPlanetCompilerHostModule::ShutdownModule()
{
    UnregisterPlanetCloudCompareSpike();
    UnregisterPlanetLitTerrainSpike();
    UnregisterPlanetDetailGpuCheck();
    if(HostStatusCommand){IConsoleManager::Get().UnregisterConsoleObject(HostStatusCommand);HostStatusCommand=nullptr;}
    UPlanetScaleTools::Shutdown();
    UToolsetRegistry::UnregisterToolsetClass(UPlanetScaleTools::StaticClass());
    UPlanetTerrainTools::ShutdownJobs();
    UToolsetRegistry::UnregisterToolsetClass(UPlanetTerrainTools::StaticClass());
    UPlanetCompilerTools::ShutdownJobs();
    UToolsetRegistry::UnregisterToolsetClass(UPlanetCompilerTools::StaticClass());
}

IMPLEMENT_PRIMARY_GAME_MODULE(FPlanetCompilerHostModule, PlanetCompilerHost, "PlanetCompilerHost");
