#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlanetDiagnosticGlobe.generated.h"

class UProceduralMeshComponent;
class FLevelEditorViewportClient;
struct FGlobalRenderData;
class FJsonObject;
class FPlanetGlobeEditorTicker;

UENUM()
enum class EPlanetGlobeMode : uint8
{
    Plate,
    Age,
    Thickness
};

/** Transient, faceted inspection of a compiled kinematic mixture history. */
UCLASS(Transient, NotPlaceable, HideCategories=(Collision, Physics, Networking, Replication, Cooking, Input, HLOD))
class APlanetDiagnosticGlobe final : public AActor
{
    GENERATED_BODY()
public:
    APlanetDiagnosticGlobe();
    virtual ~APlanetDiagnosticGlobe() override;
    virtual bool ShouldTickIfViewportsOnly() const override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void Destroyed() override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
    virtual void PostEditMove(bool bFinished) override;

    bool Initialize(TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe> InData,
        const FString& InJobId, const FString& InDisplayId, int32 InSnapshot, EPlanetGlobeMode InMode,
        bool InWorldDirtyBefore, FString& Error);
    bool ApplySnapshot(int32 Index, EPlanetGlobeMode InMode, FString& Error);
    TSharedRef<FJsonObject> Status() const;
    void StopPlayback();

    /** Focus is an explicit editor action. Show, scrub and clear preserve the camera and selection. */
    UFUNCTION(CallInEditor, Category="History|Controls")
    void FocusGlobe();

    UFUNCTION(CallInEditor, Category="History|Controls")
    void ResetHistory();

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls", meta=(ClampMin="0", UIMin="0"))
    int32 SnapshotIndex = 0;

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls")
    EPlanetGlobeMode Mode = EPlanetGlobeMode::Plate;

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls", meta=(DisplayName="Play recorded snapshots"))
    bool bPlayback = false;

    UPROPERTY(EditAnywhere, Transient, Category="History|Controls", meta=(ClampMin="0.25", ClampMax="10", UIMin="0.25", UIMax="10"))
    float PlaybackFramesPerSecond = 2.0f;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    int32 SnapshotCount = 0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    double TimeMyr = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    FString JobId;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    FString RecipeId;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    FString DisplayId;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Recorded state")
    int32 Revision = 0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    FString Scope = TEXT("Conservative kinematic mixtures on fixed cells. Dominant-owner boundaries are unresolved mixed interfaces. No terrain or geological acceptance.");

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    double MixedAreaFraction = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    int32 MixedCellCount = 0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    double UnresolvedAreaDeltaM2 = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    double UnresolvedAreaAbsM2 = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Diagnostic limits")
    double RoundoffAreaDeltaM2 = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    double SourceRadiusM = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    double DisplayRadiusCm = 1000.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    double ColorMinimum = 0.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    double ColorMaximum = 3.0;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    FString ColorUnits = TEXT("plate ID");

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Display scale")
    FString BoundaryLegend = TEXT("Cyan: divergent; orange: convergent; yellow: transform; gray: stationary. Opaque ribbons follow diagnostic cell-edge chords.");

private:
    void RebuildEdges();
    void UpdateRealtimeOverride();
    void RemoveRealtimeOverride();
    FString ColorHash() const;

    UPROPERTY(VisibleAnywhere, Transient, Category="History|Components")
    TObjectPtr<UProceduralMeshComponent> GlobeMesh;

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> EdgeOverlay;

    TSharedPtr<FPlanetGlobeEditorTicker> EditorTicker;
    TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe> Data;
    TArray<FVector> RenderVertices;
    int32 AppliedSnapshot = INDEX_NONE;
    EPlanetGlobeMode AppliedMode = EPlanetGlobeMode::Plate;
    double PlaybackAccumulator = 0.0;
    double LastApplyMilliseconds = 0.0;
    bool bWorldDirtyBefore = false;
    FLevelEditorViewportClient* RealtimeViewport = nullptr;
};
