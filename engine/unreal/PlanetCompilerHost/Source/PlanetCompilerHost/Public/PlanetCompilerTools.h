#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"
#include "PlanetCompilerTools.generated.h"

/** Bounded native history compilation and transient recorded-history diagnostics. */
UCLASS(BlueprintType, Hidden)
class UPlanetCompilerTools : public UToolsetDefinition
{
    GENERATED_BODY()
public:
    /** Start a bounded standalone compiler job. Only one job runs at a time.
     * The previous completed result expires when another job starts.
     * Seed accepts 1-64 ASCII letters, digits, underscores or hyphens.
     * Scenarios: spreading, subduction, collision, transform, rift.
     */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString StartCompile(const FString& Scenario = TEXT("spreading"),
        const FString& Seed = TEXT("1847"), int32 Steps = 20,
        double DtMyr = 0.5, int32 Cells = 16);

    /** Read a short status response for an exact job ID; never waits for compilation. */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString GetCompileStatus(const FString& JobId);

    /** Read a page of the completed JSON, maximum 32768 characters.
     * Concatenate data fields in offset order to reconstruct the compiler result.
     * Incomplete, failed, cancelled and stale jobs never expose result data.
     */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString GetCompileResult(const FString& JobId, int32 Offset = 0, int32 MaxChars = 16384);

    /** Request cancellation; the worker terminates its own subprocess.
     * Poll status for acknowledgement. Cancelling a terminal job is a no-op.
     */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString CancelCompile(const FString& JobId);

    /** Compile a prescribed spherical finite-volume history outside the game thread.
     * Global bounds: subdivisions 0-2, steps 1-32, dt 0.001-1 Myr, at most 7000 cell snapshots.
     */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString StartGlobalCompile(const FString& Recipe = TEXT("mixed"), const FString& Seed = TEXT("1847"),
        int32 Subdivisions = 1, int32 Steps = 20, double DtMyr = 1.0);

    /** Display a completed global job as a transient editor globe. Mode: plate, age or thickness. */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString ShowGlobe(const FString& JobId, int32 SnapshotIndex = 0, const FString& Mode = TEXT("plate"));

    /** Apply one cached recorded snapshot. Never advances the compiler. */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString ScrubGlobe(const FString& DisplayId, int32 SnapshotIndex, const FString& Mode);

    /** Inspect the owned native display, including its actual mesh color hash and diagnostics. */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString GetGlobeStatus();

    /** Remove only the exact owned transient display. Stale IDs are rejected. */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString ClearGlobe(const FString& DisplayId);

    /** Replay a completed global parent and compile one bounded regional catchment.
     * Resolution is 16/32/64 quads; at most 40000 node snapshots. Anchor -1 selects
     * the highest continental fraction, ties to lowest cell ID.
     */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString StartRegionCompile(const FString& ParentJobId, int32 ParentSnapshotIndex,
        int32 AnchorCellId = -1, const FString& CaseName = TEXT("mountain-coast"),
        int32 Resolution = 32, double WidthM = 32000.0, int32 Steps = 20, double DtYears = 250.0);

    /** Show a recorded catchment as a separate 1:1 transient inspection patch.
     * Modes: elevation, drainage, sediment. Collision is disabled.
     */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString ShowRegion(const FString& JobId, int32 SnapshotIndex = 0, const FString& Mode = TEXT("elevation"));

    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString ScrubRegion(const FString& DisplayId, int32 SnapshotIndex, const FString& Mode);

    /** Inspect actual mesh signatures, source frame, display transform and lake ledgers. */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString GetRegionStatus();

    /** Exact recorded triangle query in source local east/north meters. No bilinear interpolation. */
    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString QueryRegionSurface(const FString& DisplayId, double EastM, double NorthM);

    UFUNCTION(meta = (AICallable), Category = "PlanetCompiler")
    static FString ClearRegion(const FString& DisplayId);

    // Module lifecycle, not remotely callable.
    static void InitializeHost();
    static void ShutdownJobs();
};
