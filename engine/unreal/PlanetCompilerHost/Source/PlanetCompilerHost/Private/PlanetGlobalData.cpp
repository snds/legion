#include "PlanetGlobalData.h"

namespace
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;

bool Number(const FObject& Object, const TCHAR* Key, double& Value)
{
    return Object.IsValid() && Object->HasTypedField<EJson::Number>(Key)
        && Object->TryGetNumberField(Key, Value) && FMath::IsFinite(Value);
}

bool String(const FObject& Object, const TCHAR* Key, FString& Value)
{
    return Object.IsValid() && Object->HasTypedField<EJson::String>(Key)
        && Object->TryGetStringField(Key, Value) && !Value.IsEmpty();
}

bool ObjectField(const FObject& Parent, const TCHAR* Key, FObject& Value)
{
    const FObject* Found = nullptr;
    if (!Parent.IsValid() || !Parent->TryGetObjectField(Key, Found) || !Found || !Found->IsValid()) return false;
    Value = *Found;
    return true;
}

bool Array(const FObject& Parent, const TCHAR* Key, const FArray*& Value)
{
    return Parent.IsValid() && Parent->TryGetArrayField(Key, Value) && Value;
}

bool AsObject(const TSharedPtr<FJsonValue>& Value, FObject& Object)
{
    const FObject* Found = nullptr;
    if (!Value.IsValid() || !Value->TryGetObject(Found) || !Found || !Found->IsValid()) return false;
    Object = *Found;
    return true;
}

bool Scalar(const TSharedPtr<FJsonValue>& Value, double& NumberValue)
{
    return Value.IsValid() && Value->Type == EJson::Number
        && Value->TryGetNumber(NumberValue) && FMath::IsFinite(NumberValue);
}

bool Index(const TSharedPtr<FJsonValue>& Value, int32 MaximumExclusive, int32& Result)
{
    double NumberValue;
    if (!Scalar(Value, NumberValue) || NumberValue < 0.0 || NumberValue >= MaximumExclusive
        || FMath::FloorToDouble(NumberValue) != NumberValue) return false;
    Result = static_cast<int32>(NumberValue);
    return true;
}

bool Integer(const FObject& Object, const TCHAR* Key, int32 MaximumExclusive, int32& Result)
{
    return Object.IsValid() && Index(Object->TryGetField(Key), MaximumExclusive, Result);
}

bool Vector(const TSharedPtr<FJsonValue>& Value, FVector& Result, bool RequireUnit)
{
    const FArray* Coordinates = nullptr;
    double X, Y, Z;
    if (!Value.IsValid() || !Value->TryGetArray(Coordinates) || !Coordinates || Coordinates->Num() != 3
        || !Scalar((*Coordinates)[0], X) || !Scalar((*Coordinates)[1], Y) || !Scalar((*Coordinates)[2], Z)) return false;
    Result = FVector(X, Y, Z);
    return !RequireUnit || FMath::Abs(Result.SquaredLength() - 1.0) <= 1e-7;
}

bool Near(double A, double B, double Relative = 1e-7)
{
    return FMath::Abs(A - B) <= Relative * FMath::Max(1.0, FMath::Max(FMath::Abs(A), FMath::Abs(B)));
}

uint64 EdgeKey(int32 A, int32 B)
{
    return (static_cast<uint64>(FMath::Min(A, B)) << 32) | static_cast<uint32>(FMath::Max(A, B));
}

bool FaceHasEdge(const FIntVector& Face, int32 A, int32 B)
{
    return (Face.X == A && Face.Y == B) || (Face.Y == A && Face.Z == B) || (Face.Z == A && Face.X == B);
}

FLinearColor PlateColor(int32 Plate)
{
    const FLinearColor Palette[] = {
        FLinearColor(0.10f, 0.63f, 0.81f), FLinearColor(0.92f, 0.38f, 0.15f),
        FLinearColor(0.57f, 0.35f, 0.81f), FLinearColor(0.25f, 0.73f, 0.38f)};
    return Palette[Plate];
}

FLinearColor Ramp(double Position, bool Thickness)
{
    const float T = static_cast<float>(FMath::Clamp(Position, 0.0, 1.0));
    const FLinearColor Low = Thickness ? FLinearColor(0.17f, 0.10f, 0.35f) : FLinearColor(0.025f, 0.12f, 0.38f);
    const FLinearColor Middle = Thickness ? FLinearColor(0.65f, 0.24f, 0.55f) : FLinearColor(0.08f, 0.65f, 0.60f);
    const FLinearColor High(0.98f, 0.80f, 0.25f);
    return T < 0.5f ? FMath::Lerp(Low, Middle, 2.0f * T) : FMath::Lerp(Middle, High, 2.0f * T - 1.0f);
}
}

bool PrepareGlobalRenderData(const TSharedPtr<FJsonObject>& Document,
    const FGlobalCompileRequest& Request,
    TSharedPtr<const FGlobalRenderData, ESPMode::ThreadSafe>& Result, FString& Error)
{
    Result.Reset();
    const auto Fail = [&](const TCHAR* Message) { Error = Message; return false; };
    if (Request.Subdivisions < 0 || Request.Subdivisions > 2 || Request.Steps < 1 || Request.Steps > 32
        || !FMath::IsFinite(Request.DtMyr) || Request.DtMyr < 0.001 || Request.DtMyr > 1.0)
        return Fail(TEXT("Global request exceeds declared bounds."));
    const int32 FaceCount = 20 * (1 << (2 * Request.Subdivisions));
    const int32 VertexCount = 10 * (1 << (2 * Request.Subdivisions)) + 2;
    const int32 EdgeCount = FaceCount * 3 / 2;
    if (FaceCount * (Request.Steps + 1) > 7000) return Fail(TEXT("Global history exceeds the cell/snapshot budget."));

    FString Schema, Model, RecipeId, Scope;
    if (!String(Document, TEXT("schema_version"), Schema) || Schema != TEXT("planet.global.v1")
        || !String(Document, TEXT("model_version"), Model) || Model != TEXT("spherical-fv.v1")
        || !String(Document, TEXT("recipe_id"), RecipeId) || RecipeId.Len() != 24 || !RecipeId.StartsWith(TEXT("fnv1a64-"))
        || !String(Document, TEXT("scope"), Scope)) return Fail(TEXT("Unsupported global history envelope."));
    for (const TCHAR Character : RecipeId.Mid(8))
        if (!((Character >= '0' && Character <= '9') || (Character >= 'a' && Character <= 'f')))
            return Fail(TEXT("Malformed global recipe identity."));
    FObject Recipe, Mesh;
    FString Name, Seed;
    double Subdivisions, Steps, Dt, Radius;
    if (!ObjectField(Document, TEXT("recipe"), Recipe) || !String(Recipe, TEXT("name"), Name) || Name != Request.Name
        || !String(Recipe, TEXT("seed"), Seed) || Seed != Request.Seed
        || !Number(Recipe, TEXT("subdivisions"), Subdivisions) || Subdivisions != Request.Subdivisions
        || !Number(Recipe, TEXT("steps"), Steps) || Steps != Request.Steps
        || !Number(Recipe, TEXT("dt_myr"), Dt) || Dt != Request.DtMyr
        || !Number(Recipe, TEXT("radius_m"), Radius) || Radius <= 0.0 || Radius > 1e9
        || !ObjectField(Document, TEXT("mesh"), Mesh)) return Fail(TEXT("Global recipe does not match the request."));

    auto Data = MakeShared<FGlobalRenderData, ESPMode::ThreadSafe>();
    Data->RecipeId = RecipeId;
    Data->Recipe = MakeShared<FJsonObject, ESPMode::ThreadSafe>(*Recipe);
    Data->RadiusM = Radius;
    const FArray *Vertices, *Faces, *Areas, *Centroids, *Edges;
    if (!Array(Mesh, TEXT("vertices_unit"), Vertices) || Vertices->Num() != VertexCount
        || !Array(Mesh, TEXT("faces"), Faces) || Faces->Num() != FaceCount
        || !Array(Mesh, TEXT("cell_area_m2"), Areas) || Areas->Num() != FaceCount
        || !Array(Mesh, TEXT("cell_centroid_unit"), Centroids) || Centroids->Num() != FaceCount
        || !Array(Mesh, TEXT("edges"), Edges) || Edges->Num() != EdgeCount)
        return Fail(TEXT("Global mesh counts do not match the bounded subdivision."));
    TArray<FVector> SourceVertices;
    for (const auto& Value : *Vertices)
    {
        FVector Direction;
        if (!Vector(Value, Direction, true)) return Fail(TEXT("Global mesh contains a non-unit or invalid vertex."));
        SourceVertices.Add(Direction);
        Data->VerticesUnit.Add(FVector(Direction.X, -Direction.Y, Direction.Z));
    }
    TArray<FIntVector> FaceIndices;
    TArray<double> CellAreas;
    TSet<FIntVector> UniqueFaces;
    TSet<uint64> FaceEdges;
    TSet<int32> UsedVertices;
    double AreaSum = 0.0;
    for (int32 Cell = 0; Cell < FaceCount; ++Cell)
    {
        const FArray* Indices = nullptr;
        int32 A, B, C;
        double Area;
        FVector Centroid;
        if (!(*Faces)[Cell]->TryGetArray(Indices) || !Indices || Indices->Num() != 3
            || !Index((*Indices)[0], VertexCount, A) || !Index((*Indices)[1], VertexCount, B)
            || !Index((*Indices)[2], VertexCount, C) || A == B || B == C || A == C
            || !Scalar((*Areas)[Cell], Area) || Area <= 0.0 || !Vector((*Centroids)[Cell], Centroid, true))
            return Fail(TEXT("Invalid global triangle, area or centroid."));
        const FVector& P = SourceVertices[A];
        const FVector& Q = SourceVertices[B];
        const FVector& R = SourceVertices[C];
        const double Orientation = FVector::DotProduct(FVector::CrossProduct(Q - P, R - P), P + Q + R);
        const double SolidAngle = 2.0 * FMath::Atan2(FMath::Abs(FVector::DotProduct(P, FVector::CrossProduct(Q, R))),
            1.0 + FVector::DotProduct(P, Q) + FVector::DotProduct(Q, R) + FVector::DotProduct(R, P));
        if (Orientation <= 1e-12 || !Near(Area, SolidAngle * Radius * Radius))
            return Fail(TEXT("Global mesh has inward winding or inconsistent spherical area."));
        FIntVector Sorted(A, B, C);
        if (Sorted.X > Sorted.Y) Swap(Sorted.X, Sorted.Y);
        if (Sorted.Y > Sorted.Z) Swap(Sorted.Y, Sorted.Z);
        if (Sorted.X > Sorted.Y) Swap(Sorted.X, Sorted.Y);
        if (UniqueFaces.Contains(Sorted)) return Fail(TEXT("Duplicate global triangle."));
        UniqueFaces.Add(Sorted);
        FaceIndices.Emplace(A, B, C);
        CellAreas.Add(Area);
        Data->CellCentroidsSource.Add(Centroid);
        AreaSum += Area;
        FaceEdges.Add(EdgeKey(A, B)); FaceEdges.Add(EdgeKey(B, C)); FaceEdges.Add(EdgeKey(C, A));
        UsedVertices.Add(A); UsedVertices.Add(B); UsedVertices.Add(C);
        for (const int32 Vertex : {A, B, C})
        {
            Data->Triangles.Add(Data->RenderVerticesUnit.Num());
            Data->RenderVerticesUnit.Add(Data->VerticesUnit[Vertex]);
        }
    }
    if (UsedVertices.Num() != VertexCount || FaceEdges.Num() != EdgeCount || VertexCount - EdgeCount + FaceCount != 2
        || !Near(AreaSum, 4.0 * UE_DOUBLE_PI * Radius * Radius)) return Fail(TEXT("Global mesh does not close over the sphere."));
    TSet<uint64> UniqueEdges;
    for (int32 IndexValue = 0; IndexValue < EdgeCount; ++IndexValue)
    {
        FObject Edge;
        const FArray* Endpoints;
        int32 Id;
        FGlobeEdge Entry;
        double Arc;
        if (!AsObject((*Edges)[IndexValue], Edge) || !Integer(Edge, TEXT("id"), EdgeCount, Id) || Id != IndexValue
            || !Array(Edge, TEXT("vertices"), Endpoints) || Endpoints->Num() != 2
            || !Index((*Endpoints)[0], VertexCount, Entry.A) || !Index((*Endpoints)[1], VertexCount, Entry.B)
            || !Integer(Edge, TEXT("left_cell"), FaceCount, Entry.LeftCell)
            || !Integer(Edge, TEXT("right_cell"), FaceCount, Entry.RightCell) || Entry.LeftCell == Entry.RightCell
            || !Number(Edge, TEXT("arc_length_m"), Arc) || Arc <= 0.0
            || !FaceHasEdge(FaceIndices[Entry.LeftCell], Entry.A, Entry.B)
            || !FaceHasEdge(FaceIndices[Entry.RightCell], Entry.B, Entry.A)
            || !Near(Arc, Radius * FMath::Acos(FMath::Clamp(FVector::DotProduct(SourceVertices[Entry.A], SourceVertices[Entry.B]), -1.0, 1.0))))
            return Fail(TEXT("Global edge is invalid or does not join two oriented neighboring cells."));
        const uint64 Key = EdgeKey(Entry.A, Entry.B);
        if (!FaceEdges.Contains(Key) || UniqueEdges.Contains(Key)) return Fail(TEXT("Duplicate or missing global edge incidence."));
        UniqueEdges.Add(Key);
        Data->Edges.Add(Entry);
    }

    const FArray *Plates, *Packets, *Snapshots, *Events, *Allocations;
    if (!Array(Document, TEXT("plates"), Plates) || Plates->Num() != 4
        || !Array(Document, TEXT("packets"), Packets) || Packets->IsEmpty() || Packets->Num() > FaceCount + 4 * Request.Steps
        || !Array(Document, TEXT("snapshots"), Snapshots) || Snapshots->Num() != Request.Steps + 1
        || !Array(Document, TEXT("events"), Events) || Events->Num() > 200000
        || !Array(Document, TEXT("final_allocations"), Allocations) || Allocations->Num() != FaceCount)
        return Fail(TEXT("Global catalogs or history counts are invalid."));
    for (int32 PlateIndex = 0; PlateIndex < 4; ++PlateIndex)
    {
        FObject Plate;
        FString PlateName, Material;
        FVector Omega;
        int32 Id;
        if (!AsObject((*Plates)[PlateIndex], Plate) || !Integer(Plate, TEXT("id"), 4, Id) || Id != PlateIndex
            || !String(Plate, TEXT("name"), PlateName) || !Vector(Plate->TryGetField(TEXT("omega_rad_per_myr")), Omega, false)
            || !String(Plate, TEXT("initial_material"), Material) || (Material != TEXT("continental") && Material != TEXT("oceanic")))
            return Fail(TEXT("Invalid global plate catalog."));
    }
    TSet<int32> PacketIds;
    for (const auto& Value : *Packets)
    {
        FObject Packet;
        FString Material;
        int32 Id, Plate;
        double Start, End, Birth, Density, Area, Volume, Tracer;
        if (!AsObject(Value, Packet) || !Integer(Packet, TEXT("id"), Packets->Num(), Id) || Id != PacketIds.Num()
            || !Integer(Packet, TEXT("birth_plate_id"), 4, Plate) || !String(Packet, TEXT("material"), Material)
            || (Material != TEXT("continental") && Material != TEXT("oceanic"))
            || !Number(Packet, TEXT("birth_start_myr"), Start) || !Number(Packet, TEXT("birth_end_myr"), End)
            || !Number(Packet, TEXT("birth_time_myr"), Birth) || Start > Birth || Birth > End
            || !Number(Packet, TEXT("density_kg_m3"), Density) || Density <= 0.0
            || !Number(Packet, TEXT("reference_area_m2"), Area) || Area < 0.0
            || !Number(Packet, TEXT("reference_volume_m3"), Volume) || Volume < 0.0
            || !Number(Packet, TEXT("tracer_value"), Tracer) || Tracer < 0.0 || Tracer > 1.0)
            return Fail(TEXT("Invalid global packet provenance."));
        PacketIds.Add(Id);
    }
    for (int32 SnapshotIndex = 0; SnapshotIndex < Snapshots->Num(); ++SnapshotIndex)
    {
        FObject Snapshot, Ledger, Diagnostics;
        const FArray *Cells, *Boundaries, *Totals;
        int32 Id;
        double Time, Seconds;
        if (!AsObject((*Snapshots)[SnapshotIndex], Snapshot)
            || !Integer(Snapshot, TEXT("index"), Snapshots->Num(), Id) || Id != SnapshotIndex
            || !Number(Snapshot, TEXT("time_myr"), Time) || !Near(Time, SnapshotIndex * Request.DtMyr, 1e-10)
            || !Number(Snapshot, TEXT("elapsed_seconds"), Seconds) || !Near(Seconds, Time * 31557600000000.0, 1e-10)
            || !Array(Snapshot, TEXT("cells"), Cells) || Cells->Num() != FaceCount
            || !Array(Snapshot, TEXT("boundaries"), Boundaries) || Boundaries->Num() > EdgeCount
            || !Array(Snapshot, TEXT("packet_totals"), Totals) || Totals->Num() > PacketIds.Num()
            || !ObjectField(Snapshot, TEXT("ledger"), Ledger) || !ObjectField(Snapshot, TEXT("diagnostics"), Diagnostics))
            return Fail(TEXT("Invalid global snapshot envelope."));
        FGlobeSnapshot Prepared;
        Prepared.TimeMyr = Time;
        for (int32 CellIndex = 0; CellIndex < FaceCount; ++CellIndex)
        {
            FObject Cell;
            FGlobeCell Entry;
            int32 CellId, PacketId;
            double Continental, Volume, Tracer;
            if (!AsObject((*Cells)[CellIndex], Cell) || !Integer(Cell, TEXT("id"), FaceCount, CellId) || CellId != CellIndex
                || !Integer(Cell, TEXT("plate_id"), 4, Entry.Plate)
                || !Integer(Cell, TEXT("dominant_packet_id"), MAX_int32, PacketId) || !PacketIds.Contains(PacketId)
                || !Number(Cell, TEXT("continental_fraction"), Continental) || Continental < 0.0 || Continental > 1.0 + 1e-12
                || !Number(Cell, TEXT("thickness_m"), Entry.ThicknessM) || Entry.ThicknessM <= 0.0
                || !Number(Cell, TEXT("mean_age_myr"), Entry.AgeMyr) || Entry.AgeMyr < -1e-9
                || !Number(Cell, TEXT("volume_m3"), Volume) || !Near(Volume, CellAreas[CellIndex] * Entry.ThicknessM)
                || !Number(Cell, TEXT("mixed_fraction"), Entry.MixedFraction) || Entry.MixedFraction < 0.0 || Entry.MixedFraction > 1.0 + 1e-12
                || !Number(Cell, TEXT("tracer_fraction"), Tracer) || Tracer < -1e-12 || Tracer > 1.0 + 1e-12)
                return Fail(TEXT("Invalid global cell state or material reference."));
            Entry.DominantPacketId = PacketId;
            Entry.ContinentalFraction = Continental;
            Data->MaximumAgeMyr = FMath::Max(Data->MaximumAgeMyr, Entry.AgeMyr);
            Data->MaximumThicknessM = FMath::Max(Data->MaximumThicknessM, Entry.ThicknessM);
            Prepared.Cells.Add(Entry);
        }
        TSet<int32> BoundaryEdges;
        for (const auto& Value : *Boundaries)
        {
            FObject Boundary;
            FGlobeBoundary Entry;
            int32 Left, Right;
            FString Type;
            double Normal, Shear;
            if (!AsObject(Value, Boundary) || !Integer(Boundary, TEXT("edge_id"), EdgeCount, Entry.Edge)
                || BoundaryEdges.Contains(Entry.Edge) || !Integer(Boundary, TEXT("left_plate_id"), 4, Left)
                || !Integer(Boundary, TEXT("right_plate_id"), 4, Right) || Left == Right
                || Left != Prepared.Cells[Data->Edges[Entry.Edge].LeftCell].Plate
                || Right != Prepared.Cells[Data->Edges[Entry.Edge].RightCell].Plate
                || !Number(Boundary, TEXT("normal_rate_m_per_myr"), Normal) || !Number(Boundary, TEXT("shear_rate_m_per_myr"), Shear)
                || !String(Boundary, TEXT("type"), Type)) return Fail(TEXT("Invalid global boundary reference or rate."));
            if (Type == TEXT("divergent")) Entry.Color = FLinearColor(0.05f, 0.90f, 0.95f);
            else if (Type == TEXT("convergent")) Entry.Color = FLinearColor(1.0f, 0.22f, 0.08f);
            else if (Type == TEXT("transform")) Entry.Color = FLinearColor(1.0f, 0.87f, 0.15f);
            else if (Type == TEXT("stationary")) Entry.Color = FLinearColor(0.75f, 0.80f, 0.87f);
            else return Fail(TEXT("Unknown global boundary classification."));
            BoundaryEdges.Add(Entry.Edge);
            Prepared.Boundaries.Add(Entry);
        }
        for (int32 EdgeIndex = 0; EdgeIndex < EdgeCount; ++EdgeIndex)
        {
            const FGlobeEdge& Edge = Data->Edges[EdgeIndex];
            if ((Prepared.Cells[Edge.LeftCell].Plate != Prepared.Cells[Edge.RightCell].Plate) != BoundaryEdges.Contains(EdgeIndex))
                return Fail(TEXT("Global boundary map omits a dominant-owner interface."));
        }
        TSet<int32> TotalIds;
        for (const auto& Value : *Totals)
        {
            FObject Total;
            int32 PacketId;
            double Area, Volume, Moment;
            FVector Centroid;
            if (!AsObject(Value, Total) || !Integer(Total, TEXT("packet_id"), MAX_int32, PacketId)
                || !PacketIds.Contains(PacketId) || TotalIds.Contains(PacketId)
                || !Number(Total, TEXT("area_m2"), Area) || Area < 0.0
                || !Number(Total, TEXT("volume_m3"), Volume) || Volume < 0.0
                || !Number(Total, TEXT("birth_moment_m3_myr"), Moment)
                || !Vector(Total->TryGetField(TEXT("centroid_unit")), Centroid, false)
                || (Area > 0.0 ? FMath::Abs(Centroid.SquaredLength() - 1.0) > 1e-7 : !Centroid.IsNearlyZero(1e-12)))
                return Fail(TEXT("Invalid global packet totals."));
            TotalIds.Add(PacketId);
        }
        for (const TCHAR* Field : {TEXT("initial_area_m2"), TEXT("created_area_m2"), TEXT("removed_area_m2"), TEXT("present_area_m2"),
            TEXT("initial_volume_m3"), TEXT("created_volume_m3"), TEXT("removed_volume_m3"), TEXT("present_volume_m3"),
            TEXT("area_residual_m2"), TEXT("volume_residual_m3"), TEXT("deformation_area_delta_m2"),
            TEXT("unresolved_area_delta_m2"), TEXT("unresolved_area_abs_m2"), TEXT("roundoff_area_delta_m2")})
        {
            double Value;
            if (!Number(Ledger, Field, Value)) return Fail(TEXT("Missing or invalid global ledger field."));
        }
        int32 Substeps, MixedCells;
        double Cfl, MixedArea, Deficit, Excess;
        if (!Integer(Diagnostics, TEXT("substeps"), 2049, Substeps)
            || !Integer(Diagnostics, TEXT("mixed_cell_count"), FaceCount + 1, MixedCells)
            || !Number(Diagnostics, TEXT("max_cfl"), Cfl) || Cfl < 0.0 || Cfl > 0.25 + 1e-10
            || !Number(Diagnostics, TEXT("mixed_area_fraction"), MixedArea) || MixedArea < 0.0 || MixedArea > 1.0 + 1e-12
            || !Number(Diagnostics, TEXT("pre_repair_deficit_m2"), Deficit) || Deficit < 0.0
            || !Number(Diagnostics, TEXT("pre_repair_excess_m2"), Excess) || Excess < 0.0)
            return Fail(TEXT("Invalid global transport diagnostics."));
        for (const TCHAR* Field : {TEXT("unresolved_area_delta_m2"), TEXT("unresolved_area_abs_m2"), TEXT("roundoff_area_delta_m2")})
        {
            double Value;
            if (!Number(Diagnostics, Field, Value)) return Fail(TEXT("Missing or invalid global correction diagnostic."));
        }
        Prepared.MixedAreaFraction = MixedArea;
        Prepared.MixedCellCount = MixedCells;
        Number(Ledger, TEXT("unresolved_area_delta_m2"), Prepared.UnresolvedAreaDeltaM2);
        Number(Ledger, TEXT("unresolved_area_abs_m2"), Prepared.UnresolvedAreaAbsM2);
        Number(Ledger, TEXT("roundoff_area_delta_m2"), Prepared.RoundoffAreaDeltaM2);
        Data->Snapshots.Add(MoveTemp(Prepared));
    }
    for (const auto& Value : *Events)
    {
        FObject Event;
        FString Kind;
        int32 Cell, Plate;
        double Other;
        double Start, End, Area, Volume;
        const FArray* BoundaryEdges;
        if (!AsObject(Value, Event) || !String(Event, TEXT("kind"), Kind)
            || !Integer(Event, TEXT("cell_id"), FaceCount, Cell) || !Integer(Event, TEXT("plate_id"), 4, Plate)
            || !Number(Event, TEXT("other_plate_id"), Other) || Other < -1.0 || Other > 3.0 || FMath::FloorToDouble(Other) != Other
            || !Number(Event, TEXT("start_time_myr"), Start) || !Number(Event, TEXT("end_time_myr"), End)
            || Start < 0.0 || End < Start || End > Request.Steps * Request.DtMyr + 1e-9
            || !Number(Event, TEXT("area_delta_m2"), Area) || !Number(Event, TEXT("volume_delta_m3"), Volume)
            || !Array(Event, TEXT("boundary_edges"), BoundaryEdges) || BoundaryEdges->Num() > EdgeCount)
            return Fail(TEXT("Invalid global event envelope."));
        for (const auto& Edge : *BoundaryEdges)
        {
            int32 EdgeId;
            if (!Index(Edge, EdgeCount, EdgeId)) return Fail(TEXT("Global event references an unknown edge."));
        }
    }
    for (int32 CellIndex = 0; CellIndex < FaceCount; ++CellIndex)
    {
        FObject Allocation;
        const FArray* Contents;
        int32 Id;
        if (!AsObject((*Allocations)[CellIndex], Allocation) || !Integer(Allocation, TEXT("cell_id"), FaceCount, Id) || Id != CellIndex
            || !Array(Allocation, TEXT("contents"), Contents) || Contents->IsEmpty() || Contents->Num() > PacketIds.Num())
            return Fail(TEXT("Invalid final global allocation."));
        TSet<int32> Seen;
        for (const auto& Value : *Contents)
        {
            const FArray* Tuple;
            int32 PacketId;
            double Area, Volume, Moment;
            if (!Value->TryGetArray(Tuple) || !Tuple || Tuple->Num() != 4 || !Index((*Tuple)[0], MAX_int32, PacketId)
                || !PacketIds.Contains(PacketId) || Seen.Contains(PacketId)
                || !Scalar((*Tuple)[1], Area) || Area <= 0.0 || !Scalar((*Tuple)[2], Volume) || Volume <= 0.0
                || !Scalar((*Tuple)[3], Moment)) return Fail(TEXT("Invalid final global allocation tuple."));
            Seen.Add(PacketId);
        }
    }
    for (FGlobeSnapshot& Snapshot : Data->Snapshots)
    {
        for (const FGlobeCell& Cell : Snapshot.Cells)
        {
            const FLinearColor Colors[] = {PlateColor(Cell.Plate), Ramp(Cell.AgeMyr / Data->MaximumAgeMyr, false),
                Ramp(Cell.ThicknessM / Data->MaximumThicknessM, true)};
            for (int32 Mode = 0; Mode < 3; ++Mode)
                for (int32 Corner = 0; Corner < 3; ++Corner) Snapshot.Colors[Mode].Add(Colors[Mode]);
        }
    }
    Result = Data;
    Error.Reset();
    return true;
}
