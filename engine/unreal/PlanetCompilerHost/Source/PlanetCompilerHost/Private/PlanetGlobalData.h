#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

// Plain immutable data, constructed on the compiler worker. It owns no UObjects.
struct FGlobalCompileRequest
{
    FString Name;
    FString Seed;
    int32 Subdivisions = 1;
    int32 Steps = 20;
    double DtMyr = 1.0;
};

struct FGlobeEdge
{
    int32 A = 0;
    int32 B = 0;
    int32 LeftCell = 0;
    int32 RightCell = 0;
};

struct FGlobeCell
{
    int32 Plate = 0;
    int32 DominantPacketId = 0;
    double ContinentalFraction = 0.0;
    double AgeMyr = 0.0;
    double ThicknessM = 0.0;
    double MixedFraction = 0.0;
};

struct FGlobeBoundary
{
    int32 Edge = 0;
    FLinearColor Color;
};

struct FGlobeSnapshot
{
    double TimeMyr = 0.0;
    double MixedAreaFraction = 0.0;
    int32 MixedCellCount = 0;
    double UnresolvedAreaDeltaM2 = 0.0;
    double UnresolvedAreaAbsM2 = 0.0;
    double RoundoffAreaDeltaM2 = 0.0;
    TArray<FGlobeCell> Cells;
    TArray<FGlobeBoundary> Boundaries;
    // Plate, age and thickness; three equal colors per fixed triangular cell.
    TArray<FLinearColor> Colors[3];
};

struct FGlobalRenderData
{
    FString RecipeId;
    TSharedPtr<const FJsonObject, ESPMode::ThreadSafe> Recipe;
    TArray<FVector> CellCentroidsSource;
    double RadiusM = 0.0;
    double MaximumAgeMyr = 1.0;
    double MaximumThicknessM = 1.0;
    // Native unit directions: source (x,y,z) -> Unreal (x,-y,z).
    TArray<FVector> VerticesUnit;
    TArray<FVector> RenderVerticesUnit;
    TArray<int32> Triangles;
    TArray<FGlobeEdge> Edges;
    TArray<FGlobeSnapshot> Snapshots;
};

bool PrepareGlobalRenderData(const TSharedPtr<FJsonObject>& Document,
    const FGlobalCompileRequest& Request,
    TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe>& Result, FString& Error);
