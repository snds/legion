#include "PlanetDiagnosticRegion.h"

#include "PlanetRegionData.h"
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
const FText RealtimeOwner = FText::FromString(TEXT("PlanetCompiler recorded regional history"));

FString ModeName(EPlanetRegionMode Mode)
{
    if (Mode == EPlanetRegionMode::Drainage) return TEXT("drainage");
    if (Mode == EPlanetRegionMode::Sediment) return TEXT("sediment");
    return TEXT("elevation");
}
}

// Recorded-history playback belongs to editor scheduling. Actor ticks are
// suppressed by LEVELTICK_TimeOnly when the editor's background throttle wins
// its realtime override; changing that global throttle would affect user state.
class FPlanetRegionEditorTicker final : public FTickableEditorObject
{
public:
    explicit FPlanetRegionEditorTicker(APlanetDiagnosticRegion* InOwner) : Owner(InOwner) {}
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
        RETURN_QUICK_DECLARE_CYCLE_STAT(FPlanetRegionEditorTicker, STATGROUP_Tickables);
    }
private:
    TWeakObjectPtr<APlanetDiagnosticRegion> Owner;
};

APlanetDiagnosticRegion::~APlanetDiagnosticRegion() = default;

APlanetDiagnosticRegion::APlanetDiagnosticRegion()
{
    // Exactly one scheduler owns playback; no second actor tick in realtime views.
    PrimaryActorTick.bCanEverTick = false;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bIsEditorOnlyActor = true;
    GroundMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DiagnosticCells"));
    SetRootComponent(GroundMesh);
    GroundMesh->SetFlags(RF_Transient);
    GroundMesh->SetMobility(EComponentMobility::Movable);
    GroundMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GroundMesh->SetGenerateOverlapEvents(false);
    GroundMesh->SetCanEverAffectNavigation(false);
    GroundMesh->SetCastShadow(false);
    GroundMesh->bUseEditorCompositing = false;
    WaterMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DiagnosticBoundaries"));
    WaterMesh->SetupAttachment(GroundMesh);
    WaterMesh->SetFlags(RF_Transient);
    WaterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WaterMesh->SetCanEverAffectNavigation(false);
    WaterMesh->SetGenerateOverlapEvents(false);
    WaterMesh->SetCastShadow(false);
    WaterMesh->bUseEditorCompositing = false;
    WaterMesh->PrimaryComponentTick.bCanEverTick = false;
    FlowMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DiagnosticReceivers"));
    FlowMesh->SetupAttachment(GroundMesh);
    FlowMesh->SetFlags(RF_Transient);
    FlowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FlowMesh->SetCanEverAffectNavigation(false);
    FlowMesh->SetGenerateOverlapEvents(false);
    FlowMesh->SetCastShadow(false);
    FlowMesh->bUseEditorCompositing = false;
    FlowMesh->PrimaryComponentTick.bCanEverTick = false;
}

bool APlanetDiagnosticRegion::ShouldTickIfViewportsOnly() const
{
    return GetWorld() && GetWorld()->WorldType == EWorldType::Editor;
}

bool APlanetDiagnosticRegion::Initialize(TSharedPtr<const FRegionRenderData, ESPMode::ThreadSafe> InData,
    const FString& InJobId, const FString& InDisplayId, int32 InSnapshot, EPlanetRegionMode InMode,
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
    EditorTicker = MakeShared<FPlanetRegionEditorTicker>(this);
    JobId = InJobId;
    DisplayId = InDisplayId;
    RecipeId = Data->RecipeId;
    SnapshotCount = Data->Snapshots.Num();
    Scope = Data->Scope + TEXT(" Separate 1:1 tangent-plane inspection patch; no orbit-to-ground continuity or collision.");
    bWorldDirtyBefore = InWorldDirtyBefore;
    for (UProceduralMeshComponent* Mesh : {GroundMesh.Get(), WaterMesh.Get(), FlowMesh.Get()})
        Mesh->SetMaterial(0, GEngine->VertexColorViewModeMaterial_ColorOnly);
    SetActorLabel(TEXT("PlanetCompiler — recorded regional catchment (transient)"), false);
    return ApplySnapshot(InSnapshot, InMode, Error);
}

bool APlanetDiagnosticRegion::ApplySnapshot(int32 Index, EPlanetRegionMode InMode, FString& Error)
{
    check(IsInGameThread());
    if (!Data.IsValid() || !Data->Snapshots.IsValidIndex(Index) || static_cast<uint8>(InMode) > 2)
    { Error = TEXT("Unknown recorded snapshot or color mode."); return false; }
    const double Started = FPlatformTime::Seconds();
    const FRegionSnapshot& Snapshot = Data->Snapshots[Index];
    const TArray<FVector2D> Uvs;
    const TArray<FProcMeshTangent> Tangents;
    if (AppliedSnapshot == INDEX_NONE)
        GroundMesh->CreateMeshSection_LinearColor(0, Snapshot.GroundVertices, Data->Triangles, Snapshot.GroundNormals,
            Uvs, Snapshot.GroundColors[static_cast<uint8>(InMode)], Tangents, false, false);
    else
        GroundMesh->UpdateMeshSection_LinearColor(0, Snapshot.GroundVertices, Snapshot.GroundNormals,
            Uvs, Snapshot.GroundColors[static_cast<uint8>(InMode)], Tangents, false);
    const auto ApplyOverlay = [&](UProceduralMeshComponent* Mesh, const FRegionMeshBuffers& Buffers)
    {
        if (Buffers.Triangles.IsEmpty()) Mesh->ClearAllMeshSections();
        else Mesh->CreateMeshSection_LinearColor(0, Buffers.Vertices, Buffers.Triangles, Buffers.Normals,
            Uvs, Buffers.Colors, Tangents, false, false);
    };
    if (Index != AppliedSnapshot) { ApplyOverlay(WaterMesh, Snapshot.Water); ApplyOverlay(FlowMesh, Snapshot.Flow); }
    FlowMesh->SetVisibility(InMode == EPlanetRegionMode::Drainage);
    SnapshotIndex = AppliedSnapshot = Index;
    Mode = AppliedMode = InMode;
    TimeYears = Snapshot.Years;
    LakeStorageM3 = Snapshot.Lake ? Snapshot.Lake->GetNumberField(TEXT("stored_water_m3")) : 0.0;
    LakeLevelM = Snapshot.Lake ? Snapshot.Lake->GetNumberField(TEXT("level_m")) : 0.0;
    ColorMinimum = Mode == EPlanetRegionMode::Elevation ? Data->MinimumElevation : 0.0;
    ColorMaximum = Mode == EPlanetRegionMode::Elevation ? Data->MaximumElevation :
        (Mode == EPlanetRegionMode::Drainage ? Data->MaximumDischarge : Data->MaximumSedimentThickness);
    ColorUnits = Mode == EPlanetRegionMode::Drainage ? TEXT("m3/s") : TEXT("m");
    ++Revision;
    LastApplyMilliseconds = 1000.0 * (FPlatformTime::Seconds() - Started);
    if (GEditor) GEditor->RedrawLevelEditingViewports(false);
    Error.Reset();
    return true;
}

void APlanetDiagnosticRegion::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Data.IsValid() || !ShouldTickIfViewportsOnly()) return;
    UpdateRealtimeOverride();
    SnapshotIndex = FMath::Clamp(SnapshotIndex, 0, SnapshotCount - 1);
    if (static_cast<uint8>(Mode) > 2) Mode = EPlanetRegionMode::Elevation;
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

void APlanetDiagnosticRegion::UpdateRealtimeOverride()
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

void APlanetDiagnosticRegion::RemoveRealtimeOverride()
{
    if (RealtimeViewport && GEditor && GEditor->GetLevelViewportClients().Contains(RealtimeViewport))
        RealtimeViewport->RemoveRealtimeOverride(RealtimeOwner, false);
    RealtimeViewport = nullptr;
}

void APlanetDiagnosticRegion::StopPlayback()
{
    bPlayback = false;
    PlaybackAccumulator = 0.0;
    RemoveRealtimeOverride();
}

void APlanetDiagnosticRegion::Destroyed()
{
    StopPlayback();
    EditorTicker.Reset();
    Data.Reset();
    Super::Destroyed();
}

void APlanetDiagnosticRegion::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);
    if (!Data.IsValid()) return;
    SnapshotIndex = FMath::Clamp(SnapshotIndex, 0, SnapshotCount - 1);
    if (static_cast<uint8>(Mode) > 2) Mode = EPlanetRegionMode::Elevation;
    PlaybackFramesPerSecond = FMath::IsFinite(PlaybackFramesPerSecond) ? FMath::Clamp(PlaybackFramesPerSecond, 0.25f, 10.0f) : 2.0f;
    UpdateRealtimeOverride();
    FString Error;
    ApplySnapshot(SnapshotIndex, Mode, Error);
}

void APlanetDiagnosticRegion::PostEditMove(bool bFinished)
{
    Super::PostEditMove(bFinished);
    // Ribbons are local procedural geometry; component attachment follows the actor.

}

void APlanetDiagnosticRegion::FocusRegion()
{
    if (GEditor && !GEditor->PlayWorld && GetWorld() && GetWorld()->WorldType == EWorldType::Editor
        && Data.IsValid() && GroundMesh->IsRegistered() && GCurrentLevelEditingViewportClient
        && GEditor->GetLevelViewportClients().Contains(GCurrentLevelEditingViewportClient))
    {
        // Engine actor focus animates through viewport ticks. Explicit inspection
        // must also work when background viewport ticking is throttled.
        GCurrentLevelEditingViewportClient->ToggleOrbitCamera(false);
        GCurrentLevelEditingViewportClient->SetViewRotation(FRotator(-35.0, -45.0, 0.0));
        GCurrentLevelEditingViewportClient->FocusViewportOnBox(GroundMesh->Bounds.GetBox(), true);
        GEditor->RedrawLevelEditingViewports(false);
    }
}

void APlanetDiagnosticRegion::ResetHistory()
{
    StopPlayback();
    FString Error;
    ApplySnapshot(0, EPlanetRegionMode::Elevation, Error);
}

namespace RegionStatus
{
TArray<TSharedPtr<FJsonValue>> Values(std::initializer_list<double> List)
{
    TArray<TSharedPtr<FJsonValue>> Out;
    for (double V : List) Out.Add(MakeShared<FJsonValueNumber>(V));
    return Out;
}
TArray<TSharedPtr<FJsonValue>> Vector(const FVector& V) { return Values({V.X,V.Y,V.Z}); }
TSharedRef<FJsonObject> Point(const FVector& V)
{
    auto O=MakeShared<FJsonObject>(); O->SetNumberField(TEXT("x"),V.X); O->SetNumberField(TEXT("y"),V.Y); O->SetNumberField(TEXT("z"),V.Z); return O;
}
}

FString APlanetDiagnosticRegion::BufferHash(int32 Kind) const
{
    const FProcMeshSection* Section=GroundMesh->GetProcMeshSection(0);
    if (!Section) return FString();
    uint64 Hash=14695981039346656037ull;
    const auto Byte=[&](uint8 V) { Hash^=V; Hash*=1099511628211ull; };
    const auto Text=[&](const FString& V) { FTCHARToUTF8 U(*V); for(int32 I=0;I<U.Length();++I) Byte(static_cast<uint8>(U.Get()[I])); };
    if (Kind==2) for(uint32 Index:Section->ProcIndexBuffer) Text(FString::Printf(TEXT("%u\n"),Index));
    else for(const FProcMeshVertex& V:Section->ProcVertexBuffer)
    {
        if(Kind==0) for(uint8 C:{V.Color.R,V.Color.G,V.Color.B,V.Color.A}) Byte(C);
        else Text(FString::Printf(TEXT("%.6f,%.6f,%.6f\n"),V.Position.X,V.Position.Y,V.Position.Z));
    }
    return FString::Printf(TEXT("fnv1a64-%016llx"),static_cast<unsigned long long>(Hash));
}

TSharedRef<FJsonObject> APlanetDiagnosticRegion::Status() const
{
    using namespace RegionStatus;
    auto O=MakeShared<FJsonObject>();
    O->SetBoolField(TEXT("ok"),true);
    O->SetBoolField(TEXT("visible"),Data.IsValid()&&AppliedSnapshot!=INDEX_NONE);
    O->SetStringField(TEXT("display_id"),DisplayId); O->SetStringField(TEXT("job_id"),JobId); O->SetStringField(TEXT("recipe_id"),RecipeId);
    O->SetNumberField(TEXT("snapshot_index"),AppliedSnapshot); O->SetNumberField(TEXT("snapshot_count"),SnapshotCount);
    O->SetNumberField(TEXT("time_years"),TimeYears); O->SetStringField(TEXT("mode"),ModeName(AppliedMode)); O->SetNumberField(TEXT("revision"),Revision);
    O->SetStringField(TEXT("actor_ref_path"),GetPathName()); O->SetObjectField(TEXT("actor_location_cm"),Point(GetActorLocation()));
    O->SetBoolField(TEXT("world_dirty_before"),bWorldDirtyBefore); O->SetBoolField(TEXT("world_package_dirty"),GetWorld()&&GetWorld()->GetOutermost()->IsDirty());
    O->SetBoolField(TEXT("playback"),bPlayback); O->SetBoolField(TEXT("editor_ticker_registered"),EditorTicker.IsValid());
    O->SetBoolField(TEXT("actor_tick_registered"),PrimaryActorTick.IsTickFunctionRegistered());
    O->SetStringField(TEXT("playback_scheduler"),TEXT("editor ticker; independent of viewport realtime throttling"));
    O->SetNumberField(TEXT("last_apply_ms"),LastApplyMilliseconds);
    O->SetStringField(TEXT("color_hash"),BufferHash(0)); O->SetStringField(TEXT("vertex_hash"),BufferHash(1)); O->SetStringField(TEXT("triangle_hash"),BufferHash(2));
    O->SetStringField(TEXT("hash_encoding"),TEXT("fnv1a64: actual CPU mesh RGBA bytes; vertices UTF-8 %.6f,%.6f,%.6f newline cm; unsigned decimal indices one per line; source triangle order"));
    O->SetBoolField(TEXT("collision_enabled"),GroundMesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision);
    O->SetNumberField(TEXT("display_cm_per_source_m"),100.0);
    O->SetStringField(TEXT("coordinate_mapping"),TEXT("Source local east,north,up meters -> native (100*x,-100*y,100*z) centimeters; separate diagnostic placement; no vertical exaggeration."));
    auto Transform=MakeShared<FJsonObject>(); const FTransform T=GroundMesh->GetComponentTransform(); const FQuat Q=T.GetRotation();
    Transform->SetArrayField(TEXT("location_cm"),Vector(T.GetLocation())); Transform->SetArrayField(TEXT("rotation_quat_xyzw"),Values({Q.X,Q.Y,Q.Z,Q.W})); Transform->SetArrayField(TEXT("scale_xyz"),Vector(T.GetScale3D()));
    O->SetObjectField(TEXT("inspection_transform"),Transform);
    const FProcMeshSection* Ground=GroundMesh->GetProcMeshSection(0); const FProcMeshSection* Water=WaterMesh->GetProcMeshSection(0);
    O->SetNumberField(TEXT("vertex_count"),Ground?Ground->ProcVertexBuffer.Num():0); O->SetNumberField(TEXT("triangle_count"),Ground?Ground->ProcIndexBuffer.Num()/3:0);
    O->SetNumberField(TEXT("water_vertex_count"),Water?Water->ProcVertexBuffer.Num():0); O->SetNumberField(TEXT("water_triangle_count"),Water?Water->ProcIndexBuffer.Num()/3:0);
    O->SetNumberField(TEXT("color_minimum"),ColorMinimum); O->SetNumberField(TEXT("color_maximum"),ColorMaximum); O->SetStringField(TEXT("color_units"),ColorUnits);
    O->SetStringField(TEXT("color_scale"),AppliedMode==EPlanetRegionMode::Drainage?TEXT("log1p(value)/log1p(maximum); fixed across recorded history"):TEXT("linear; fixed across recorded history"));
    O->SetStringField(TEXT("water_reconstruction"),WaterReconstruction); O->SetStringField(TEXT("scope"),Scope);
    O->SetStringField(TEXT("material_ref_path"),GroundMesh->GetMaterial(0)?GroundMesh->GetMaterial(0)->GetPathName():FString());
    if(Data && Data->Snapshots.IsValidIndex(AppliedSnapshot))
    {
        const FRegionSnapshot& S=Data->Snapshots[AppliedSnapshot]; const FRegionCompileRequest& R=Data->Request;
        O->SetNumberField(TEXT("elapsed_seconds"),S.Seconds); O->SetNumberField(TEXT("node_count"),Data->XY.Num());
        O->SetNumberField(TEXT("lake_water_triangle_count"),S.LakeTriangles); O->SetNumberField(TEXT("coastal_water_triangle_count"),S.CoastalTriangles);
        O->SetNumberField(TEXT("flow_segment_count"),S.FlowSegments); O->SetBoolField(TEXT("flow_visible"),FlowMesh->IsVisible());
        O->SetStringField(TEXT("parent_job_id"),R.ParentJobId); O->SetStringField(TEXT("parent_recipe_id"),R.ParentRecipeId);
        O->SetNumberField(TEXT("parent_snapshot_index"),R.ParentSnapshot); O->SetNumberField(TEXT("parent_time_myr"),R.ParentTimeMyr); O->SetNumberField(TEXT("anchor_cell_id"),R.SourceCell);
        auto Frame=MakeShared<FJsonObject>(); Frame->SetArrayField(TEXT("origin_planet_m"),Vector(Data->Origin)); Frame->SetArrayField(TEXT("east_unit"),Vector(Data->East)); Frame->SetArrayField(TEXT("north_unit"),Vector(Data->North)); Frame->SetArrayField(TEXT("up_unit"),Vector(Data->Up)); Frame->SetStringField(TEXT("height_datum"),TEXT("local tangent plane")); Frame->SetNumberField(TEXT("planar_radial_offset_bound_m"),Data->PlanarOffsetBoundM);
        O->SetObjectField(TEXT("source_frame"),Frame);
        if(S.Lake) O->SetObjectField(TEXT("lake"),ConstCastSharedPtr<FJsonObject>(S.Lake)); else O->SetField(TEXT("lake"),MakeShared<FJsonValueNull>());
        O->SetObjectField(TEXT("water_ledger"),ConstCastSharedPtr<FJsonObject>(S.WaterLedger)); O->SetObjectField(TEXT("solid_ledger"),ConstCastSharedPtr<FJsonObject>(S.SolidLedger)); O->SetObjectField(TEXT("diagnostics"),ConstCastSharedPtr<FJsonObject>(S.Diagnostics));
    }
    return O;
}

TSharedPtr<FJsonObject> APlanetDiagnosticRegion::Query(double EastM,double NorthM,FString& Error) const
{
    using namespace RegionStatus;
    if(!Data || !FMath::IsFinite(EastM)||!FMath::IsFinite(NorthM)||FMath::Abs(EastM)>Data->Request.WidthM*0.5||FMath::Abs(NorthM)>Data->Request.WidthM*0.5)
    { Error=TEXT("Query must be finite and inside the recorded regional square."); return nullptr; }
    const FProcMeshSection* Section=GroundMesh->GetProcMeshSection(0);
    if(!Section) { Error=TEXT("Recorded ground mesh is unavailable."); return nullptr; }
    const auto Source=[](const FVector& P) { return FVector(P.X/100.0,-P.Y/100.0,P.Z/100.0); };
    // Iteration in authoritative index order resolves shared edges to the lowest triangle ID.
    for(int32 I=0;I<Section->ProcIndexBuffer.Num();I+=3)
    {
        const FVector A=Source(Section->ProcVertexBuffer[Section->ProcIndexBuffer[I]].Position);
        const FVector B=Source(Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+1]].Position);
        const FVector C=Source(Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+2]].Position);
        const double Den=(B.Y-C.Y)*(A.X-C.X)+(C.X-B.X)*(A.Y-C.Y);
        if(FMath::Abs(Den)<1e-20) continue;
        const double U=((B.Y-C.Y)*(EastM-C.X)+(C.X-B.X)*(NorthM-C.Y))/Den;
        const double V=((C.Y-A.Y)*(EastM-C.X)+(A.X-C.X)*(NorthM-C.Y))/Den;
        const double W=1.0-U-V;
        if(U < -1e-10 || V < -1e-10 || W < -1e-10) continue;
        const FVector P=A*U+B*V+C*W, Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
        auto O=MakeShared<FJsonObject>(); O->SetBoolField(TEXT("ok"),true); O->SetStringField(TEXT("display_id"),DisplayId); O->SetStringField(TEXT("job_id"),JobId); O->SetStringField(TEXT("recipe_id"),RecipeId); O->SetNumberField(TEXT("snapshot_index"),AppliedSnapshot);
        O->SetNumberField(TEXT("triangle_id"),I/3); O->SetArrayField(TEXT("barycentric"),Values({U,V,W})); O->SetArrayField(TEXT("source_local_m"),Vector(P)); O->SetArrayField(TEXT("normal_local"),Vector(Normal));
        O->SetArrayField(TEXT("source_planet_m"),Vector(Data->Origin+Data->East*P.X+Data->North*P.Y+Data->Up*P.Z));
        O->SetObjectField(TEXT("world_position_cm"),Point(GroundMesh->GetComponentTransform().TransformPosition(FVector(P.X*100,-P.Y*100,P.Z*100))));
        O->SetBoolField(TEXT("collision_enabled"),false); O->SetStringField(TEXT("query_semantics"),TEXT("Actual recorded ground section vertices and triangles; lowest triangle ID at shared edges; barycentric tolerance 1e-10; collision disabled."));
        Error.Reset(); return O;
    }
    Error=TEXT("No authoritative triangle contains the query."); return nullptr;
}
