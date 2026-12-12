#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlanetDiagnosticRegion.generated.h"

class UProceduralMeshComponent;
class FLevelEditorViewportClient;
struct FRegionRenderData;
class FJsonObject;
class FPlanetRegionEditorTicker;

UENUM()
enum class EPlanetRegionMode : uint8
{
    Elevation,
    Drainage,
    Sediment
};

/** Transient, faceted inspection of a compiled kinematic mixture history. */
UCLASS(Transient, NotPlaceable, HideCategories=(Collision, Physics, Networking, Replication, Cooking, Input, HLOD))
class APlanetDiagnosticRegion final : public AActor
{
    GENERATED_BODY()
public:
    APlanetDiagnosticRegion();
    virtual ~APlanetDiagnosticRegion() override;
    virtual bool ShouldTickIfViewportsOnly() const override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void Destroyed() override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
    virtual void PostEditMove(bool bFinished) override;

    bool Initialize(TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> InData,
        const FString& InJobId, const FString& InDisplayId, int32 InSnapshot, EPlanetRegionMode InMode,
        bool InWorldDirtyBefore, FString& Error);
    bool ApplySnapshot(int32 Index, EPlanetRegionMode InMode, FString& Error);
    TSharedRef<FJsonObject> Status() const;
    void StopPlayback();

    /** Focus is an explicit editor action. Show, scrub and clear preserve the camera and selection. */
    UFUNCTION(CallInEditor, Category="History|Controls")
    void FocusRegion();

    UFUNCTION(CallInEditor, Category="History|Controls")
    void ResetHistory();

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls", meta=(ClampMin="0", UIMin="0"))
    int32 SnapshotIndex = 0;

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls")
    EPlanetRegionMode Mode = EPlanetRegionMode::Elevation;

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls", meta=(DisplayName="Play recorded snapshots"))
    bool bPlayback = false;

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls", meta=(ClampMin="0.25", ClampMax="10", UIMin="0.25", UIMax="10"))
    float PlaybackFramesPerSecond = 2.0f;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    int32 SnapshotCount = 0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    double TimeYears = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    FString JobId;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    FString RecipeId;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    FString DisplayId;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    int32 Revision = 0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    FString Scope;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    FString WaterReconstruction = TEXT("Lake: fully wet triangles only; partial shoreline triangles omitted. Coast: actual ocean-incident triangles clipped at sea level inside the patch. Neither mesh volume is finite reservoir storage. Flow ribbons mark connectivity, not channel width.");

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    double LakeStorageM3 = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    double LakeLevelM = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    double DisplayCmPerSourceM = 100.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    double ColorMinimum = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    double ColorMaximum = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    FString ColorUnits;

    TSharedPtr<FJsonObject> Query(double EastM, double NorthM, FString& Error) const;

private:
    void UpdateRealtimeOverride();
    void RemoveRealtimeOverride();
    FString BufferHash(int32 Kind) const;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Components")
    TObjectPtr<UProceduralMeshComponent> GroundMesh;

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> WaterMesh;

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> FlowMesh;

    TSharedPtr<FPlanetRegionEditorTicker> EditorTicker;
    TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> Data;
    int32 AppliedSnapshot = INDEX_NONE;
    EPlanetRegionMode AppliedMode = EPlanetRegionMode::Elevation;
    double PlaybackAccumulator = 0.0;
    double LastApplyMilliseconds = 0.0;
    bool bWorldDirtyBefore = false;
    FLevelEditorViewportClient* RealtimeViewport = nullptr;
};
