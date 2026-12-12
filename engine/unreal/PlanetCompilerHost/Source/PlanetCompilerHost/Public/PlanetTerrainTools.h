#pragma once
#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"
#include "PlanetTerrainTools.generated.h"

UCLASS(BlueprintType,Hidden)
class UPlanetTerrainTools : public UToolsetDefinition
{
    GENERATED_BODY()
public:
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler")
    static FString StartTerrainBuild(const FString& RegionJobId,int32 SnapshotIndex=0,const FString& Selection=TEXT("mixed"),double MaxErrorM=10,double PinEastM=0,double PinNorthM=0,double PinRadiusM=0);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetTerrainBuildStatus(const FString& JobId);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetTerrainBuildResult(const FString& JobId,int32 Offset=0,int32 MaxChars=16384);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString CancelTerrainBuild(const FString& JobId);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString ShowTerrain(const FString& JobId,const FString& Mode=TEXT("elevation"));
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetTerrainStatus(const FString& DisplayId);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString QueryTerrainSurface(const FString& DisplayId,double EastM,double NorthM);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString TraceTerrainSurface(const FString& DisplayId,double EastM,double NorthM);
    /** Up to 256 [east_m,north_m] pairs. Each pair executes a CPU buffer query and a real engine trace. */
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString ProbeTerrainSurfaces(const FString& DisplayId,const FString& PointsJson);
    /** Paged JSON of the actual uploaded float vertices and indices, with their active identity. */
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetTerrainMesh(const FString& DisplayId,int32 Offset=0,int32 MaxChars=16384);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString ClearTerrain(const FString& DisplayId);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartTerrainTracking(const FString& DisplayId,double MaxErrorPx=1.5,double MergeRatio=0.7,double PinRadiusM=0);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetTerrainTrackingStatus(const FString& TrackingId);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StopTerrainTracking(const FString& TrackingId);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetTerrainTrackingLog(const FString& TrackingId,int32 Offset=0,int32 MaxChars=16384);
    /** Bounded evidence driver: 1-64 [world_x_cm,world_y_cm,world_z_cm,pitch_deg,yaw_deg,roll_deg] poses. */
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StartTerrainCameraPath(const FString& TrackingId,const FString& PosesJson,double IntervalMs=30);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString GetTerrainCameraPathStatus(const FString& TrackingId,const FString& PathId);
    UFUNCTION(meta=(AICallable),Category="PlanetCompiler") static FString StopTerrainCameraPath(const FString& TrackingId,const FString& PathId);
    static void InitializeHost();
    static void ShutdownJobs();
};
