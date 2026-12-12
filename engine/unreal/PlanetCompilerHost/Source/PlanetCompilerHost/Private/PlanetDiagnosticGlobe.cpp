#include "PlanetDiagnosticGlobe.h"

#include "PlanetGlobalData.h"
#include "ProceduralMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "LevelEditorViewport.h"
#include "TickableEditorObject.h"
#include "Materials/Material.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace
{
const FText RealtimeOwner = FText::FromString(TEXT("PlanetCompiler recorded history"));

FString ModeName(EPlanetGlobeMode Mode)
{
    if (Mode == EPlanetGlobeMode::Age) return TEXT("age");
    if (Mode == EPlanetGlobeMode::Thickness) return TEXT("thickness");
    return TEXT("plate");
}
}

// Recorded-history playback belongs to editor scheduling. Actor ticks are
// suppressed by LEVELTICK_TimeOnly when the editor's background throttle wins
// its realtime override; changing that global throttle would affect user state.
class FPlanetGlobeEditorTicker final : public FTickableEditorObject
{
public:
    explicit FPlanetGlobeEditorTicker(APlanetDiagnosticGlobe* InOwner) : Owner(InOwner) {}
    virtual bool IsTickable() const override
    {
        return Owner.IsValid() && Owner->bPlayback && Owner->ShouldTickIfViewportsOnly()
            && GEditor && !GEditor->PlayWorld;
    }
    virtual void Tick(float DeltaSeconds) override
    {
        if (Owner.IsValid()) Owner->Tick(DeltaSeconds);
    }
    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(FPlanetGlobeEditorTicker, STATGROUP_Tickables);
    }
private:
    TWeakObjectPtr<APlanetDiagnosticGlobe> Owner;
};

APlanetDiagnosticGlobe::~APlanetDiagnosticGlobe() = default;

APlanetDiagnosticGlobe::APlanetDiagnosticGlobe()
{
    // Exactly one scheduler owns playback; no second actor tick in realtime views.
    PrimaryActorTick.bCanEverTick = false;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bIsEditorOnlyActor = true;
    GlobeMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DiagnosticCells"));
    SetRootComponent(GlobeMesh);
    GlobeMesh->SetFlags(RF_Transient);
    GlobeMesh->SetMobility(EComponentMobility::Movable);
    GlobeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GlobeMesh->SetGenerateOverlapEvents(false);
    GlobeMesh->SetCanEverAffectNavigation(false);
    GlobeMesh->SetCastShadow(false);
    GlobeMesh->bUseEditorCompositing = false;
    EdgeOverlay = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DiagnosticBoundaries"));
    EdgeOverlay->SetupAttachment(GlobeMesh);
    EdgeOverlay->SetFlags(RF_Transient);
    EdgeOverlay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    EdgeOverlay->SetCanEverAffectNavigation(false);
    EdgeOverlay->SetGenerateOverlapEvents(false);
    EdgeOverlay->SetCastShadow(false);
    EdgeOverlay->bUseEditorCompositing = false;
    EdgeOverlay->PrimaryComponentTick.bCanEverTick = false;
}

bool APlanetDiagnosticGlobe::ShouldTickIfViewportsOnly() const
{
    return GetWorld() && GetWorld()->WorldType == EWorldType::Editor;
}

bool APlanetDiagnosticGlobe::Initialize(TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe> InData,
    const FString& InJobId, const FString& InDisplayId, int32 InSnapshot, EPlanetGlobeMode InMode,
    bool InWorldDirtyBefore, FString& Error)
{
    check(IsInGameThread());
    if (!InData.IsValid() || !GEngine || !GEngine->VertexColorViewModeMaterial_ColorOnly
        || !GEngine->VertexColorViewModeMaterial_ColorOnly->GetShadingModels().HasShadingModel(MSM_Unlit)
        || GEngine->VertexColorViewModeMaterial_ColorOnly->GetBlendMode() != BLEND_Opaque)
    {
        Error = TEXT("Validated history or preloaded opaque unlit vertex-color material is unavailable.");
        return false;
    }
    Data = MoveTemp(InData);
    EditorTicker = MakeShared<FPlanetGlobeEditorTicker>(this);
    JobId = InJobId;
    DisplayId = InDisplayId;
    RecipeId = Data->RecipeId;
    SourceRadiusM = Data->RadiusM;
    SnapshotCount = Data->Snapshots.Num();
    bWorldDirtyBefore = InWorldDirtyBefore;
    RenderVertices.Reset(Data->RenderVerticesUnit.Num());
    for (const FVector& Direction : Data->RenderVerticesUnit) RenderVertices.Add(Direction * DisplayRadiusCm);
    // This preloaded engine material is explicitly unlit. The older
    // VertexColorMaterial mixes a lit base with emissive and washes out data.
    GlobeMesh->SetMaterial(0, GEngine->VertexColorViewModeMaterial_ColorOnly);
    EdgeOverlay->SetMaterial(0, GEngine->VertexColorViewModeMaterial_ColorOnly);
    SetActorLabel(TEXT("PlanetCompiler — recorded global history (transient)"), false);
    return ApplySnapshot(InSnapshot, InMode, Error);
}

bool APlanetDiagnosticGlobe::ApplySnapshot(int32 Index, EPlanetGlobeMode InMode, FString& Error)
{
    check(IsInGameThread());
    if (!Data.IsValid() || !Data->Snapshots.IsValidIndex(Index) || static_cast<uint8>(InMode) > 2)
    {
        Error = TEXT("Unknown recorded snapshot or color mode.");
        return false;
    }
    const double Started = FPlatformTime::Seconds();
    const FGlobeSnapshot& Snapshot = Data->Snapshots[Index];
    const TArray<FVector2D> EmptyUvs;
    const TArray<FProcMeshTangent> EmptyTangents;
    if (AppliedSnapshot == INDEX_NONE)
        GlobeMesh->CreateMeshSection_LinearColor(0, RenderVertices, Data->Triangles, Data->RenderVerticesUnit,
            EmptyUvs, Snapshot.Colors[static_cast<uint8>(InMode)], EmptyTangents, false, false);
    else
        GlobeMesh->UpdateMeshSection_LinearColor(0, RenderVertices, Data->RenderVerticesUnit,
            EmptyUvs, Snapshot.Colors[static_cast<uint8>(InMode)], EmptyTangents, false);
    SnapshotIndex = AppliedSnapshot = Index;
    Mode = AppliedMode = InMode;
    TimeMyr = Snapshot.TimeMyr;
    MixedAreaFraction = Snapshot.MixedAreaFraction;
    MixedCellCount = Snapshot.MixedCellCount;
    UnresolvedAreaDeltaM2 = Snapshot.UnresolvedAreaDeltaM2;
    UnresolvedAreaAbsM2 = Snapshot.UnresolvedAreaAbsM2;
    RoundoffAreaDeltaM2 = Snapshot.RoundoffAreaDeltaM2;
    ColorMinimum = 0.0;
    ColorMaximum = Mode == EPlanetGlobeMode::Plate ? 3.0 : (Mode == EPlanetGlobeMode::Age ? Data->MaximumAgeMyr : Data->MaximumThicknessM);
    ColorUnits = Mode == EPlanetGlobeMode::Plate ? TEXT("plate ID") : (Mode == EPlanetGlobeMode::Age ? TEXT("Myr") : TEXT("m"));
    RebuildEdges();
    ++Revision;
    LastApplyMilliseconds = 1000.0 * (FPlatformTime::Seconds() - Started);
    if (GEditor) GEditor->RedrawLevelEditingViewports(false);
    Error.Reset();
    return true;
}

void APlanetDiagnosticGlobe::RebuildEdges()
{
    if (!Data.IsValid() || !Data->Snapshots.IsValidIndex(AppliedSnapshot)) return;
    // Debug line batches use the editor compositor, which deliberately shows
    // occluded lines as dashes. Opaque procedural ribbons use ordinary scene
    // depth instead, so rear edges cannot appear through the globe.
    TArray<FVector> Vertices, Normals;
    TArray<int32> Triangles;
    TArray<FLinearColor> Colors;
    Vertices.Reserve(Data->Edges.Num() * 8);
    Normals.Reserve(Data->Edges.Num() * 8);
    Triangles.Reserve(Data->Edges.Num() * 12);
    Colors.Reserve(Data->Edges.Num() * 8);
    TMap<int32, FLinearColor> BoundaryColors;
    for (const FGlobeBoundary& Boundary : Data->Snapshots[AppliedSnapshot].Boundaries)
        BoundaryColors.Add(Boundary.Edge, Boundary.Color);
    for (int32 EdgeIndex = 0; EdgeIndex < Data->Edges.Num(); ++EdgeIndex)
    {
        const FGlobeEdge& Edge = Data->Edges[EdgeIndex];
        const FLinearColor* BoundaryColor = BoundaryColors.Find(EdgeIndex);
        const FLinearColor Color = BoundaryColor ? *BoundaryColor : FLinearColor(0.012f, 0.018f, 0.028f);
        const double Width = BoundaryColor ? 7.0 : 3.0;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const int32 Cell = Side == 0 ? Edge.LeftCell : Edge.RightCell;
            const FVector A = Data->VerticesUnit[Side == 0 ? Edge.A : Edge.B] * DisplayRadiusCm;
            const FVector B = Data->VerticesUnit[Side == 0 ? Edge.B : Edge.A] * DisplayRadiusCm;
            FVector C = FVector::ZeroVector;
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                const FVector Candidate = Data->RenderVerticesUnit[Cell * 3 + Corner] * DisplayRadiusCm;
                if (!Candidate.Equals(A, 1e-6) && !Candidate.Equals(B, 1e-6)) { C = Candidate; break; }
            }
            // Native clockwise fronts have an outward normal opposite their
            // cross product. Each half-ribbon remains inside its planar face.
            const FVector Normal = -FVector::CrossProduct(B - A, C - A).GetSafeNormal();
            const FVector Tangent = (B - A).GetSafeNormal();
            const double Altitude = ((C - A) - Tangent * FVector::DotProduct(C - A, Tangent)).Length();
            const double Fraction = FMath::Min(Width / FMath::Max(Altitude, 1.0), 0.1);
            const FVector Lift = Normal * 1.5;
            const int32 Base = Vertices.Num();
            Vertices.Append({A + Lift, B + Lift, FMath::Lerp(B, C, Fraction) + Lift, FMath::Lerp(A, C, Fraction) + Lift});
            Triangles.Append({Base, Base + 1, Base + 2, Base, Base + 2, Base + 3});
            for (int32 Corner = 0; Corner < 4; ++Corner) { Normals.Add(Normal); Colors.Add(Color); }
        }
    }
    const TArray<FVector2D> EmptyUvs;
    const TArray<FProcMeshTangent> EmptyTangents;
    if (!EdgeOverlay->GetProcMeshSection(0))
        EdgeOverlay->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, EmptyUvs, Colors, EmptyTangents, false, false);
    else
        EdgeOverlay->UpdateMeshSection_LinearColor(0, Vertices, Normals, EmptyUvs, Colors, EmptyTangents, false);
}

void APlanetDiagnosticGlobe::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Data.IsValid() || !ShouldTickIfViewportsOnly()) return;
    UpdateRealtimeOverride();
    SnapshotIndex = FMath::Clamp(SnapshotIndex, 0, SnapshotCount - 1);
    if (static_cast<uint8>(Mode) > 2) Mode = EPlanetGlobeMode::Plate;
    if (bPlayback)
    {
        const double Rate = FMath::IsFinite(PlaybackFramesPerSecond) ? FMath::Clamp(PlaybackFramesPerSecond, 0.25f, 10.0f) : 2.0f;
        PlaybackAccumulator += FMath::Clamp(static_cast<double>(DeltaSeconds), 0.0, 0.5);
        const int32 Advances = FMath::FloorToInt(PlaybackAccumulator * Rate);
        if (Advances > 0)
        {
            PlaybackAccumulator -= Advances / Rate;
            SnapshotIndex = (SnapshotIndex + Advances) % SnapshotCount;
        }
    }
    if (SnapshotIndex != AppliedSnapshot || Mode != AppliedMode)
    {
        FString Error;
        ApplySnapshot(SnapshotIndex, Mode, Error);
    }
}

void APlanetDiagnosticGlobe::UpdateRealtimeOverride()
{
    if (!bPlayback) { RemoveRealtimeOverride(); return; }
    if (!GEditor || !GCurrentLevelEditingViewportClient) return;
    if (RealtimeViewport != GCurrentLevelEditingViewportClient)
    {
        RemoveRealtimeOverride();
        RealtimeViewport = GCurrentLevelEditingViewportClient;
        RealtimeViewport->AddRealtimeOverride(true, RealtimeOwner);
    }
}

void APlanetDiagnosticGlobe::RemoveRealtimeOverride()
{
    if (RealtimeViewport && GEditor && GEditor->GetLevelViewportClients().Contains(RealtimeViewport))
        RealtimeViewport->RemoveRealtimeOverride(RealtimeOwner, false);
    RealtimeViewport = nullptr;
}

void APlanetDiagnosticGlobe::StopPlayback()
{
    bPlayback = false;
    PlaybackAccumulator = 0.0;
    RemoveRealtimeOverride();
}

void APlanetDiagnosticGlobe::Destroyed()
{
    StopPlayback();
    EditorTicker.Reset();
    Data.Reset();
    Super::Destroyed();
}

void APlanetDiagnosticGlobe::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);
    if (!Data.IsValid()) return;
    SnapshotIndex = FMath::Clamp(SnapshotIndex, 0, SnapshotCount - 1);
    if (static_cast<uint8>(Mode) > 2) Mode = EPlanetGlobeMode::Plate;
    PlaybackFramesPerSecond = FMath::IsFinite(PlaybackFramesPerSecond) ? FMath::Clamp(PlaybackFramesPerSecond, 0.25f, 10.0f) : 2.0f;
    UpdateRealtimeOverride();
    FString Error;
    ApplySnapshot(SnapshotIndex, Mode, Error);
}

void APlanetDiagnosticGlobe::PostEditMove(bool bFinished)
{
    Super::PostEditMove(bFinished);
    // Ribbons are local procedural geometry; component attachment follows the actor.

}

void APlanetDiagnosticGlobe::FocusGlobe()
{
    if (GEditor && !GEditor->PlayWorld && GetWorld() && GetWorld()->WorldType == EWorldType::Editor)
    {
        GEditor->MoveViewportCamerasToActor(*this, true);
        GEditor->RedrawLevelEditingViewports(false);
    }
}

void APlanetDiagnosticGlobe::ResetHistory()
{
    StopPlayback();
    FString Error;
    ApplySnapshot(0, EPlanetGlobeMode::Plate, Error);
}

FString APlanetDiagnosticGlobe::ColorHash() const
{
    const FProcMeshSection* Section = GlobeMesh->GetProcMeshSection(0);
    if (!Section) return FString();
    uint64 Hash = 14695981039346656037ull;
    for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
        for (const uint8 Channel : {Vertex.Color.R, Vertex.Color.G, Vertex.Color.B, Vertex.Color.A})
        { Hash ^= Channel; Hash *= 1099511628211ull; }
    return FString::Printf(TEXT("fnv1a64-%016llx"), static_cast<unsigned long long>(Hash));
}

TSharedRef<FJsonObject> APlanetDiagnosticGlobe::Status() const
{
    auto Object = MakeShared<FJsonObject>();
    Object->SetBoolField(TEXT("ok"), true);
    Object->SetBoolField(TEXT("visible"), Data.IsValid() && AppliedSnapshot != INDEX_NONE);
    Object->SetStringField(TEXT("display_id"), DisplayId);
    Object->SetStringField(TEXT("job_id"), JobId);
    Object->SetStringField(TEXT("recipe_id"), RecipeId);
    Object->SetNumberField(TEXT("snapshot_index"), AppliedSnapshot);
    Object->SetNumberField(TEXT("snapshot_count"), SnapshotCount);
    Object->SetNumberField(TEXT("time_myr"), TimeMyr);
    Object->SetStringField(TEXT("mode"), ModeName(AppliedMode));
    Object->SetNumberField(TEXT("cell_count"), Data.IsValid() ? Data->RenderVerticesUnit.Num() / 3 : 0);
    Object->SetNumberField(TEXT("edge_count"), Data.IsValid() ? Data->Edges.Num() : 0);
    Object->SetNumberField(TEXT("boundary_count"), Data.IsValid() && Data->Snapshots.IsValidIndex(AppliedSnapshot)
        ? Data->Snapshots[AppliedSnapshot].Boundaries.Num() : 0);
    Object->SetNumberField(TEXT("revision"), Revision);
    Object->SetStringField(TEXT("actor_ref_path"), GetPathName());
    auto Location = MakeShared<FJsonObject>();
    Location->SetNumberField(TEXT("x"), GetActorLocation().X);
    Location->SetNumberField(TEXT("y"), GetActorLocation().Y);
    Location->SetNumberField(TEXT("z"), GetActorLocation().Z);
    Object->SetObjectField(TEXT("actor_location_cm"), Location);
    Object->SetNumberField(TEXT("source_radius_m"), SourceRadiusM);
    Object->SetNumberField(TEXT("display_radius_cm"), DisplayRadiusCm);
    Object->SetBoolField(TEXT("world_dirty_before"), bWorldDirtyBefore);
    Object->SetBoolField(TEXT("world_package_dirty"), GetWorld() && GetWorld()->GetOutermost()->IsDirty());
    Object->SetBoolField(TEXT("playback"), bPlayback);
    Object->SetStringField(TEXT("playback_scheduler"), TEXT("editor ticker; independent of viewport realtime throttling"));
    Object->SetBoolField(TEXT("editor_ticker_registered"), EditorTicker.IsValid());
    Object->SetBoolField(TEXT("actor_tick_registered"), PrimaryActorTick.IsTickFunctionRegistered());
    Object->SetNumberField(TEXT("last_apply_ms"), LastApplyMilliseconds);
    Object->SetStringField(TEXT("color_hash"), ColorHash());
    Object->SetStringField(TEXT("material_ref_path"), GlobeMesh->GetMaterial(0) ? GlobeMesh->GetMaterial(0)->GetPathName() : FString());
    Object->SetStringField(TEXT("edge_rendering"), TEXT("opaque face ribbons; ordinary scene depth; no editor debug compositor"));
    const FProcMeshSection* EdgeSection = EdgeOverlay->GetProcMeshSection(0);
    Object->SetNumberField(TEXT("overlay_vertex_count"), EdgeSection ? EdgeSection->ProcVertexBuffer.Num() : 0);
    Object->SetNumberField(TEXT("overlay_triangle_count"), EdgeSection ? EdgeSection->ProcIndexBuffer.Num() / 3 : 0);
    Object->SetNumberField(TEXT("color_minimum"), ColorMinimum);
    Object->SetNumberField(TEXT("color_maximum"), ColorMaximum);
    Object->SetStringField(TEXT("color_units"), ColorUnits);
    Object->SetNumberField(TEXT("mixed_area_fraction"), MixedAreaFraction);
    Object->SetNumberField(TEXT("mixed_cell_count"), MixedCellCount);
    Object->SetNumberField(TEXT("unresolved_area_delta_m2"), UnresolvedAreaDeltaM2);
    Object->SetNumberField(TEXT("unresolved_area_abs_m2"), UnresolvedAreaAbsM2);
    Object->SetNumberField(TEXT("roundoff_area_delta_m2"), RoundoffAreaDeltaM2);
    Object->SetStringField(TEXT("scope"), Scope);
    Object->SetStringField(TEXT("coordinate_mapping"), TEXT("Source RHS (x,y,z) -> native (x,-y,z); source outward faces become native clockwise fronts."));
    return Object;
}
