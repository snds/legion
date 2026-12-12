#pragma once
#include "PlanetGlobalData.h"

struct FRegionCompileRequest
{
    FGlobalCompileRequest Global;
    FString ParentJobId, ParentRecipeId;
    TSharedPtr<const FJsonObject, ESPMode::ThreadSafe> ParentRecipe;
    int32 ParentSnapshot = 0, SourceCell = 0;
    double ParentTimeMyr = 0.0, ParentRadiusM = 0.0;
    FGlobeCell Source;
    FVector SourceDirection;
    FString CaseName = TEXT("mountain-coast");
    int32 Resolution = 32, Steps = 20;
    double WidthM = 32000.0, DtYears = 250.0;
};

struct FRegionMeshBuffers
{
    TArray<FVector> Vertices, Normals;
    TArray<int32> Triangles;
    TArray<FLinearColor> Colors;
};
struct FRegionSnapshot
{
    double Years = 0.0, Seconds = 0.0;
    TArray<FVector> GroundVertices, GroundNormals;
    TArray<FLinearColor> GroundColors[3];
    TArray<double> GroundZ, Sediment, Discharge, WaterDepth;
    TArray<int32> Receiver;
    FRegionMeshBuffers Water, Flow;
    int32 FlowSegments = 0, LakeTriangles = 0, CoastalTriangles = 0;
    TSharedPtr<const FJsonObject> Lake, WaterLedger, SolidLedger, Diagnostics;
};
struct FRegionRenderData
{
    FString RecipeId, Scope;
    FRegionCompileRequest Request;
    FVector Origin, East, North, Up;
    double PlanarOffsetBoundM = 0.0, SeaLevelM = 0.0;
    double MinimumElevation = MAX_dbl, MaximumElevation = -MAX_dbl;
    double MaximumDischarge = 0.0, MaximumSedimentThickness = 0.0;
    TArray<FVector2D> XY;
    TArray<int32> Triangles;
    TArray<double> NodeAreas;
    TArray<FRegionSnapshot> Snapshots;
};
bool PrepareRegionRenderData(const TSharedPtr<FJsonObject>& Document, const FRegionCompileRequest& Request,
    TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe>& Result, FString& Error);
