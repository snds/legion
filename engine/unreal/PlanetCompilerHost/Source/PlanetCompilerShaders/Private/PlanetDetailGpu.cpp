#include "PlanetDetailGpu.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "GlobalShader.h"
#include "HAL/PlatformTime.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "ShaderParameterStruct.h"

#include <type_traits>

class FDetailTileCS final : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FDetailTileCS);
    SHADER_USE_PARAMETER_STRUCT(FDetailTileCS, FGlobalShader);

    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FDetailTile>, DetailTiles)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, DetailInputs)
        SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, DetailHeights)
        SHADER_PARAMETER(uint32, DetailTileCount)
    END_SHADER_PARAMETER_STRUCT()

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

IMPLEMENT_GLOBAL_SHADER(FDetailTileCS, "/PlanetCore/DetailTile.usf", "DetailTileCS", SF_Compute);

class FDetailTileMasterCS final : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FDetailTileMasterCS);
    SHADER_USE_PARAMETER_STRUCT(FDetailTileMasterCS, FGlobalShader);

    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FDetailTile>, DetailTiles)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, DetailMaster)
        SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<float>, DetailHeights)
        SHADER_PARAMETER(uint32, DetailTileCount)
    END_SHADER_PARAMETER_STRUCT()

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

IMPLEMENT_GLOBAL_SHADER(FDetailTileMasterCS, "/PlanetCore/DetailTile.usf", "DetailTileMasterCS", SF_Compute);

namespace PlanetDetailGpu
{
namespace
{
// Shared by both kernels: Second is per-vertex inputs (DetailTileCS) or the master
// (DetailTileMasterCS); the shaders differ only in that one buffer.
template <class ShaderType>
FResult Run(TConstArrayView<uint8> Frames, uint32 FrameBytes, TConstArrayView<FVector4f> Second, bool bSecondIsMaster)
{
    FResult Result;
    const uint32 TileCount = FrameBytes ? Frames.Num() / FrameBytes : 0;
    if (TileCount == 0 || Frames.Num() % FrameBytes != 0 || TileCount > 65535 || Second.Num() == 0 ||
        (!bSecondIsMaster && uint32(Second.Num()) != TileCount * VerticesPerTile))
    {
        Result.Error = TEXT("frame bytes, tile count and inputs do not agree");
        return Result;
    }
    Result.Heights.SetNumZeroed(TileCount * VerticesPerTile);
    TArray<uint8> FrameData(Frames);
    TArray<FVector4f> SecondData(Second);
    FResult* Out = &Result;

    ENQUEUE_RENDER_COMMAND(PlanetDetailTiles)(
        [FrameData = MoveTemp(FrameData), SecondData = MoveTemp(SecondData), FrameBytes, TileCount, bSecondIsMaster, Out](
            FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            FRDGBufferRef Tiles = CreateStructuredBuffer(GraphBuilder, TEXT("PlanetDetail.Tiles"), FrameBytes, TileCount,
                FrameData.GetData(), FrameData.Num());
            FRDGBufferRef SecondBuffer = CreateStructuredBuffer(GraphBuilder,
                bSecondIsMaster ? TEXT("PlanetDetail.Master") : TEXT("PlanetDetail.Inputs"), sizeof(FVector4f), SecondData.Num(),
                SecondData.GetData(), SecondData.Num() * sizeof(FVector4f));
            FRDGBufferRef Heights = GraphBuilder.CreateBuffer(
                FRDGBufferDesc::CreateStructuredDesc(sizeof(float), Out->Heights.Num()), TEXT("PlanetDetail.Heights"));

            typename ShaderType::FParameters* Parameters = GraphBuilder.AllocParameters<typename ShaderType::FParameters>();
            Parameters->DetailTiles = GraphBuilder.CreateSRV(Tiles);
            if constexpr (std::is_same_v<ShaderType, FDetailTileMasterCS>) Parameters->DetailMaster = GraphBuilder.CreateSRV(SecondBuffer);
            else Parameters->DetailInputs = GraphBuilder.CreateSRV(SecondBuffer);
            Parameters->DetailHeights = GraphBuilder.CreateUAV(Heights);
            Parameters->DetailTileCount = TileCount;

            TShaderMapRef<ShaderType> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
            const int32 Groups = FMath::DivideAndRoundUp(int32(TileQuads + 1), 8);  // DETAIL_GROUP in DetailTileKernel.ush.
            FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("PlanetDetailTiles %u", TileCount), Shader, Parameters,
                FIntVector(Groups, Groups, int32(TileCount)));

            FRHIGPUBufferReadback Readback(TEXT("PlanetDetail.Readback"));
            const uint32 Bytes = Out->Heights.Num() * sizeof(float);
            AddEnqueueCopyPass(GraphBuilder, &Readback, Heights, Bytes);

            const double Start = FPlatformTime::Seconds();
            GraphBuilder.Execute();
            RHICmdList.SubmitCommandsAndFlushGPU();
            RHICmdList.BlockUntilGPUIdle();
            Out->SubmitToIdleMs = (FPlatformTime::Seconds() - Start) * 1000.0;

            if (const void* Data = Readback.Lock(Bytes))
            {
                FMemory::Memcpy(Out->Heights.GetData(), Data, Bytes);
                Readback.Unlock();
                Out->bOk = true;
            }
            else
            {
                Out->Error = TEXT("GPU readback returned no data");
            }
        });
    FlushRenderingCommands();
    return Result;
}
}

FResult RunTiles(TConstArrayView<uint8> Frames, uint32 FrameBytes, TConstArrayView<FVector4f> Inputs)
{
    return Run<FDetailTileCS>(Frames, FrameBytes, Inputs, false);
}

FResult RunTilesFromMaster(TConstArrayView<uint8> Frames, uint32 FrameBytes, TConstArrayView<FVector4f> MasterInputs)
{
    return Run<FDetailTileMasterCS>(Frames, FrameBytes, MasterInputs, true);
}
}
