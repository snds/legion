// PlanetCompiler.DetailGpuCheck: runs the World Engine detail kernel on this editor's GPU,
// holds it to the portable core's double reference (the same fixture and limits as
// scripts/check-detail-shader.py), then times a large batch. Writes
// Saved/PlanetDetailGpuCheck.json. Development check only; changes no planet.
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Logging/LogMacros.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PlanetDetailGpu.h"

THIRD_PARTY_INCLUDES_START
#include "planet/detail_fixture.hpp"
#include "planet/world_master.hpp"
THIRD_PARTY_INCLUDES_END

DEFINE_LOG_CATEGORY_STATIC(LogPlanetDetailGpu, Log, All);

namespace
{
IConsoleObject* DetailGpuCheckCommand = nullptr;

void RunDetailGpuCheck()
{
    using namespace planet::world;
    static_assert(PlanetDetailGpu::TileQuads == tile_quads, "shader tile size must match the core");
    const double BakeStart = FPlatformTime::Seconds();
    const DetailFixture Fixture = make_detail_fixture(6);
    const double BakeMs = (FPlatformTime::Seconds() - BakeStart) * 1000.0;

    const uint32 FrameBytes = sizeof(GpuTileFrame);
    TConstArrayView<uint8> Frames(reinterpret_cast<const uint8*>(Fixture.frames.data()), int32(Fixture.frames.size() * FrameBytes));
    TConstArrayView<FVector4f> Inputs(reinterpret_cast<const FVector4f*>(Fixture.inputs.data()), int32(Fixture.inputs.size() / 4));
    const PlanetDetailGpu::FResult Run = PlanetDetailGpu::RunTiles(Frames, FrameBytes, Inputs);
    if (!Run.bOk)
    {
        UE_LOG(LogPlanetDetailGpu, Error, TEXT("DetailGpuCheck: %s"), *Run.Error);
        return;
    }
    const std::vector<float> Gpu(Run.Heights.GetData(), Run.Heights.GetData() + Run.Heights.Num());
    // Strict: the C++ float mirror to 0.1 mm from level 16. Loose: reference limits only, for
    // GPU compilers that contract or reorder float maths.
    const DetailCheck Strict = check_detail_fixture(Fixture, Gpu, 1e-4);
    const DetailCheck Loose = check_detail_fixture(Fixture, Gpu, -1.0);

    // The master-sampling kernel: the shader reads the master, no per-vertex CPU work.
    TConstArrayView<FVector4f> Master(reinterpret_cast<const FVector4f*>(Fixture.master_inputs.data()), int32(Fixture.master_inputs.size()));
    const PlanetDetailGpu::FResult MasterRun = PlanetDetailGpu::RunTilesFromMaster(Frames, FrameBytes, Master);
    if (!MasterRun.bOk)
    {
        UE_LOG(LogPlanetDetailGpu, Error, TEXT("DetailGpuCheck (master sampling): %s"), *MasterRun.Error);
        return;
    }
    const std::vector<float> GpuMaster(MasterRun.Heights.GetData(), MasterRun.Heights.GetData() + MasterRun.Heights.Num());
    const DetailCheck MasterStrict = check_detail_fixture(Fixture, GpuMaster, 1e-4, true);
    const DetailCheck MasterLoose = check_detail_fixture(Fixture, GpuMaster, -1.0, true);

    // Throughput: 4,096 tiles (4.5 M vertices) built by repeating the fixture's tiles.
    const int32 BatchTiles = 4096, FixtureTiles = int32(Fixture.frames.size());
    TArray<uint8> BatchFrames;
    TArray<FVector4f> BatchInputs;
    BatchFrames.Reserve(BatchTiles * FrameBytes);
    BatchInputs.Reserve(BatchTiles * PlanetDetailGpu::VerticesPerTile);
    for (int32 T = 0; T < BatchTiles; ++T)
    {
        const int32 Source = T % FixtureTiles;
        BatchFrames.Append(Frames.Slice(Source * FrameBytes, FrameBytes));
        BatchInputs.Append(Inputs.Slice(Source * PlanetDetailGpu::VerticesPerTile, PlanetDetailGpu::VerticesPerTile));
    }
    PlanetDetailGpu::RunTiles(BatchFrames, FrameBytes, BatchInputs);  // Warm: shader and allocations.
    const PlanetDetailGpu::FResult Batch = PlanetDetailGpu::RunTiles(BatchFrames, FrameBytes, BatchInputs);
    PlanetDetailGpu::RunTilesFromMaster(BatchFrames, FrameBytes, Master);
    const PlanetDetailGpu::FResult MasterBatch = PlanetDetailGpu::RunTilesFromMaster(BatchFrames, FrameBytes, Master);

    const FString Json = FString::Printf(
        TEXT("{\"rhi\":\"%s\",\"fixture_bake_ms\":%.1f,\"strict\":%s,\"loose\":%s,\"master_strict\":%s,\"master_loose\":%s,")
        TEXT("\"batch_tiles\":%d,\"batch_submit_to_idle_ms\":%.3f,\"us_per_tile\":%.3f,\"master_batch_submit_to_idle_ms\":%.3f,\"master_us_per_tile\":%.3f}"),
        GDynamicRHI ? GDynamicRHI->GetName() : TEXT("unknown"), BakeMs, UTF8_TO_TCHAR(Strict.json().c_str()), UTF8_TO_TCHAR(Loose.json().c_str()),
        UTF8_TO_TCHAR(MasterStrict.json().c_str()), UTF8_TO_TCHAR(MasterLoose.json().c_str()),
        BatchTiles, Batch.SubmitToIdleMs, Batch.SubmitToIdleMs * 1000.0 / BatchTiles,
        MasterBatch.SubmitToIdleMs, MasterBatch.SubmitToIdleMs * 1000.0 / BatchTiles);
    const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("PlanetDetailGpuCheck.json"));
    FFileHelper::SaveStringToFile(Json, *Path);
    UE_LOG(LogPlanetDetailGpu, Display, TEXT("DetailGpuCheck %s (strict %s), master sampling %s (strict %s): %s"),
        Loose.ok ? TEXT("PASS") : TEXT("FAIL"), Strict.ok ? TEXT("pass") : TEXT("fail"),
        MasterLoose.ok ? TEXT("PASS") : TEXT("FAIL"), MasterStrict.ok ? TEXT("pass") : TEXT("fail"), *Json);
}
}

void RegisterPlanetDetailGpuCheck()
{
    DetailGpuCheckCommand = IConsoleManager::Get().RegisterConsoleCommand(TEXT("PlanetCompiler.DetailGpuCheck"),
        TEXT("Run both World Engine detail kernels (given inputs, and sampling the master) on this GPU against the portable core's reference and time 4,096-tile batches."),
        FConsoleCommandDelegate::CreateStatic(&RunDetailGpuCheck));
}

void UnregisterPlanetDetailGpuCheck()
{
    if (DetailGpuCheckCommand)
    {
        IConsoleManager::Get().UnregisterConsoleObject(DetailGpuCheckCommand);
        DetailGpuCheckCommand = nullptr;
    }
}
