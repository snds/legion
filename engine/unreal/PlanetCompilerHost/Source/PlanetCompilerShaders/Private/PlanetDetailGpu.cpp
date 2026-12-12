#include "PlanetDetailGpu.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "GlobalShader.h"
#include "HAL/PlatformTime.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "ShaderParameterStruct.h"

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

namespace PlanetDetailGpu
{
FResult RunTiles(TConstArrayView<uint8> Frames, uint32 FrameBytes, TConstArrayView<FVector4f> Inputs)
{
    FResult Result;
    const uint32 TileCount = FrameBytes ? Frames.Num() / FrameBytes : 0;
    if (TileCount == 0 || Frames.Num() % FrameBytes != 0 || uint32(Inputs.Num()) != TileCount * VerticesPerTile || TileCount > 65535)
    {
        Result.Error = TEXT("frame bytes, tile count and inputs do not agree");
        return Result;
    }
    Result.Heights.SetNumZeroed(TileCount * VerticesPerTile);
    TArray<uint8> FrameData(Frames);
    TArray<FVector4f> InputData(Inputs);
    FResult* Out = &Result;

    ENQUEUE_RENDER_COMMAND(PlanetDetailTiles)(
        [FrameData = MoveTemp(FrameData), InputData = MoveTemp(InputData), FrameBytes, TileCount, Out](FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            FRDGBufferRef Tiles = CreateStructuredBuffer(GraphBuilder, TEXT("PlanetDetail.Tiles"), FrameBytes, TileCount,
                FrameData.GetData(), FrameData.Num());
            FRDGBufferRef In = CreateStructuredBuffer(GraphBuilder, TEXT("PlanetDetail.Inputs"), sizeof(FVector4f), InputData.Num(),
                InputData.GetData(), InputData.Num() * sizeof(FVector4f));
            FRDGBufferRef Heights = GraphBuilder.CreateBuffer(
                FRDGBufferDesc::CreateStructuredDesc(sizeof(float), Out->Heights.Num()), TEXT("PlanetDetail.Heights"));

            FDetailTileCS::FParameters* Parameters = GraphBuilder.AllocParameters<FDetailTileCS::FParameters>();
            Parameters->DetailTiles = GraphBuilder.CreateSRV(Tiles);
            Parameters->DetailInputs = GraphBuilder.CreateSRV(In);
            Parameters->DetailHeights = GraphBuilder.CreateUAV(Heights);
            Parameters->DetailTileCount = TileCount;

            TShaderMapRef<FDetailTileCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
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
