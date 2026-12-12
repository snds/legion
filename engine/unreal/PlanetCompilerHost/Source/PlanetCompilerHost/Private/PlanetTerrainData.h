#pragma once
#include "PlanetRegionData.h"
#include <atomic>

struct FTerrainRequest
{
    FString RegionJobId, Selection = TEXT("mixed");
    TArray<FString> LeafKeys;
    int32 Snapshot = 0;
    double MaxErrorM = 10, PinEastM = 0, PinNorthM = 0, PinRadiusM = 0;
    TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> Region;
};
struct FTerrainLeaf
{
    FString Key;
    int32 Level=0, X=0, Y=0, Span=0, Step=0, Mask=0, First=0, Count=0;
    double ErrorM=0;
};
struct FTerrainData
{
    FTerrainRequest Request;
    FString SourceId, RevisionId;
    int32 MaxLevel=0;
    double ErrorMarginM=0, MaxErrorM=0, PrepareMilliseconds=0;
    double MinimumM=0, MaximumM=0;
    TArray<int32> NodeIds, Triangles, TriangleLeaves;
    TArray<FVector> Vertices, Normals;
    TArray<FLinearColor> Colors[3];
    TArray<FTerrainLeaf> Leaves;
};

// Internal game-thread bridge; never exposed through reflection or MCP.
bool CapturePlanetRegion(const FString& JobId, int32 Snapshot,
    TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe>& Out, FString& Error);
FString TerrainSourceText(const FTerrainRequest& Request);
FString TerrainHash(const FString& Text);
bool PrepareTerrain(const TSharedPtr<FJsonObject>& Document, const FTerrainRequest& Request,
    TSharedPtr<const FTerrainData, ESPMode::ThreadSafe>& Result, FString& Error,
    const std::atomic<bool>* Cancel = nullptr, double Deadline = 0);
bool TerrainSourceQuery(const FTerrainRequest& Request, double EastM, double NorthM, FVector& Point, FVector& Normal, int32& Triangle);
double TerrainOverlayError(const TArray<FVector>& Emitted, const TArray<FVector>& Source);
