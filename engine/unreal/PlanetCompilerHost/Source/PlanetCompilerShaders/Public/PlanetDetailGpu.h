#pragma once

#include "CoreMinimal.h"
#include "Math/Vector4.h"

// Runs the World Engine detail tile kernel (engine/core/shaders/DetailTile.usf) on the
// editor's GPU. Frames are planet::world::GpuTileFrame records, packed by the portable core;
// Inputs are (DETAIL_TILE_QUADS + 1)^2 float4 offsets per tile. Heights come back above each
// tile's h_ref, in metres, in the same vertex order. Call from the game thread; it blocks
// until the GPU finishes.
namespace PlanetDetailGpu
{
static constexpr uint32 TileQuads = 32;
static constexpr uint32 VerticesPerTile = (TileQuads + 1) * (TileQuads + 1);

struct FResult
{
    TArray<float> Heights;
    double SubmitToIdleMs = 0.0;  // Wall time from graph execution to GPU idle (upload, dispatch, copy).
    bool bOk = false;
    FString Error;
};

PLANETCOMPILERSHADERS_API FResult RunTiles(TConstArrayView<uint8> Frames, uint32 FrameBytes, TConstArrayView<FVector4f> Inputs);
}
