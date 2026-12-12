#include "PlanetRegionData.h"

namespace RegionJson
{
using Obj = TSharedPtr<FJsonObject>;
using Arr = TArray<TSharedPtr<FJsonValue>>;
bool Num(const Obj& O, const TCHAR* K, double& V) { return O && O->HasTypedField<EJson::Number>(K) && O->TryGetNumberField(K,V) && FMath::IsFinite(V); }
bool Str(const Obj& O, const TCHAR* K, FString& V) { return O && O->HasTypedField<EJson::String>(K) && O->TryGetStringField(K,V) && !V.IsEmpty(); }
bool Object(const Obj& O, const TCHAR* K, Obj& V) { const Obj* P=nullptr; if (!O || !O->TryGetObjectField(K,P) || !P || !*P) return false; V=*P; return true; }
bool Array(const Obj& O,const TCHAR* K,const Arr*& V) { return O && O->TryGetArrayField(K,V) && V; }
bool Scalar(const TSharedPtr<FJsonValue>& V,double& X) { return V && V->Type==EJson::Number && V->TryGetNumber(X) && FMath::IsFinite(X); }
bool Int(const TSharedPtr<FJsonValue>& V,int32 Low,int32 High,int32& X) { double D; if (!Scalar(V,D)||D<Low||D>High||FMath::FloorToDouble(D)!=D) return false; X=static_cast<int32>(D); return true; }
bool Integer(const Obj& O,const TCHAR* K,int32 Low,int32 High,int32& X) { return O && Int(O->TryGetField(K),Low,High,X); }
bool Vector(const TSharedPtr<FJsonValue>& V,FVector& X) { const Arr* A=nullptr; double a,b,c; if (!V||!V->TryGetArray(A)||!A||A->Num()!=3||!Scalar((*A)[0],a)||!Scalar((*A)[1],b)||!Scalar((*A)[2],c)) return false; X=FVector(a,b,c); return true; }
bool Near(double A,double B,double T=1e-8) { return FMath::IsFinite(A)&&FMath::IsFinite(B)&&FMath::Abs(A-B)<=T*FMath::Max(1.0,FMath::Max(FMath::Abs(A),FMath::Abs(B))); }
bool Equal(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B)
{
    if (!A||!B||A->Type!=B->Type) return false;
    switch(A->Type)
    {
        case EJson::Number: return A->AsNumber()==B->AsNumber();
        case EJson::String: return A->AsString()==B->AsString();
        case EJson::Boolean: return A->AsBool()==B->AsBool();
        case EJson::Null: return true;
        case EJson::Array: { const auto& X=A->AsArray(); const auto& Y=B->AsArray(); if(X.Num()!=Y.Num()) return false; for(int32 I=0;I<X.Num();++I) if(!Equal(X[I],Y[I])) return false; return true; }
        case EJson::Object: { const auto& X=A->AsObject()->Values; const auto& Y=B->AsObject()->Values; if(X.Num()!=Y.Num()) return false; for(const auto& P:X) { const auto* V=Y.Find(P.Key); if(!V||!Equal(P.Value,*V)) return false; } return true; }
        default: return false;
    }
}
bool EqualObject(const Obj& A,const TSharedPtr<const FJsonObject,ESPMode::ThreadSafe>& B)
{
    if(!A||!B||A->Values.Num()!=B->Values.Num()) return false;
    for(const auto& P:A->Values) { const auto* Other=B->Values.Find(P.Key); if(!Other||!Equal(P.Value,*Other)) return false; }
    return true;
}
bool Values(const Obj& O,const TCHAR* K,int32 Count,TArray<double>& V)
{
    const Arr* A; if(!Array(O,K,A)||A->Num()!=Count) return false;
    V.Reserve(Count); for(const auto& X:*A) { double D; if(!Scalar(X,D)) return false; V.Add(D); } return true;
}
bool Indices(const Obj& O,const TCHAR* K,int32 Count,int32 Low,int32 High,TArray<int32>& V)
{
    const Arr* A; if(!Array(O,K,A)||A->Num()!=Count) return false;
    V.Reserve(Count); for(const auto& X:*A) { int32 D; if(!Int(X,Low,High,D)) return false; V.Add(D); } return true;
}
uint64 Edge(int32 A,int32 B) { return (static_cast<uint64>(FMath::Min(A,B))<<32)|static_cast<uint32>(FMath::Max(A,B)); }
FLinearColor Ramp(double T)
{
    const FLinearColor Low(0.035f,0.09f,0.24f),Mid(0.07f,0.49f,0.39f),High(0.93f,0.66f,0.18f);
    const float V=static_cast<float>(FMath::Clamp(T,0.0,1.0)); return V<0.5f?FMath::Lerp(Low,Mid,V*2):FMath::Lerp(Mid,High,V*2-1);
}
}

bool PrepareRegionRenderData(const TSharedPtr<FJsonObject>& Document,const FRegionCompileRequest& R,
    TSharedPtr<const FRegionRenderData,ESPMode::ThreadSafe>& Result,FString& Error)
{
    using namespace RegionJson;
    Result.Reset();
    const auto Fail=[&](const TCHAR* M) { Error=M; return false; };
    if((R.Resolution!=16&&R.Resolution!=32&&R.Resolution!=64)||R.Steps<1||R.Steps>32
        ||!FMath::IsFinite(R.WidthM)||R.WidthM<8000||R.WidthM>64000||!FMath::IsFinite(R.DtYears)||R.DtYears<0.001||R.DtYears>250)
        return Fail(TEXT("Regional request exceeds bounds."));
    const int32 N=R.Resolution,Side=N+1,Count=Side*Side,TriangleCount=2*N*N;
    if(Count*(R.Steps+1)>40000||!R.ParentRecipe) return Fail(TEXT("Regional work budget or parent descriptor is invalid."));
    FString Schema,Model,Id,Scope;
    Obj Recipe,Source,ParentRecipe,Frame,Grid,Units;
    double V;
    if(!Str(Document,TEXT("schema_version"),Schema)||Schema!=TEXT("planet.catchment.v1")
        ||!Str(Document,TEXT("model_version"),Model)||Model!=TEXT("conditioned-drainage.v1")
        ||!Str(Document,TEXT("recipe_id"),Id)||Id.Len()!=24||!Id.StartsWith(TEXT("fnv1a64-"))
        ||!Str(Document,TEXT("scope"),Scope)||!Object(Document,TEXT("recipe"),Recipe)||!Object(Document,TEXT("global_source"),Source)
        ||!Object(Document,TEXT("frame"),Frame)||!Object(Document,TEXT("grid"),Grid)||!Object(Document,TEXT("units"),Units))
        return Fail(TEXT("Unsupported regional envelope."));
    for(TCHAR C:Id.Mid(8)) if(!((C>='0'&&C<='9')||(C>='a'&&C<='f'))) return Fail(TEXT("Invalid regional identity."));
    FString Name;
    if(!Str(Recipe,TEXT("case_name"),Name)||Name!=R.CaseName||!Num(Recipe,TEXT("resolution"),V)||V!=N
        ||!Num(Recipe,TEXT("width_m"),V)||V!=R.WidthM||!Num(Recipe,TEXT("steps"),V)||V!=R.Steps
        ||!Num(Recipe,TEXT("dt_years"),V)||V!=R.DtYears) return Fail(TEXT("Regional recipe mismatches request."));
    // The native API exposes only the bounded preset surface. Preserve and
    // type-check every declared coefficient instead of accepting scalar coercion.
    for(const TCHAR* K:{TEXT("rain_m_per_year"),TEXT("erosion_m_per_year"),TEXT("runoff_fraction"),TEXT("discharge_reference_m3_s"),TEXT("discharge_exponent"),TEXT("slope_exponent"),TEXT("transport_coefficient"),TEXT("initial_sediment_m"),TEXT("bedrock_inventory_m"),TEXT("relief_m"),TEXT("transverse_relief_m"),TEXT("coastal_depth_m"),TEXT("plane_slope"),TEXT("lake_center_u"),TEXT("lake_center_v"),TEXT("lake_radius_fraction"),TEXT("lake_floor_m"),TEXT("lake_bowl_rise_m"),TEXT("initial_lake_water_m3"),TEXT("coastal_retention_fraction"),TEXT("max_ground_change_m"),TEXT("receiver_drop_fraction"),TEXT("routing_tolerance_m"),TEXT("sea_level_m")})
        if(!Num(Recipe,K,V)) return Fail(TEXT("Missing or mistyped regional coefficient."));
    for(const TCHAR* K:{TEXT("rain_m_per_year"),TEXT("erosion_m_per_year"),TEXT("runoff_fraction"),TEXT("discharge_reference_m3_s"),TEXT("discharge_exponent"),TEXT("slope_exponent"),TEXT("transport_coefficient"),TEXT("initial_sediment_m"),TEXT("bedrock_inventory_m"),TEXT("relief_m"),TEXT("transverse_relief_m"),TEXT("coastal_depth_m"),TEXT("plane_slope"),TEXT("lake_center_u"),TEXT("lake_center_v"),TEXT("lake_radius_fraction"),TEXT("lake_bowl_rise_m"),TEXT("initial_lake_water_m3"),TEXT("coastal_retention_fraction"),TEXT("max_ground_change_m"),TEXT("receiver_drop_fraction"),TEXT("routing_tolerance_m")})
        if(Recipe->GetNumberField(K)<0) return Fail(TEXT("Negative forcing, material or process coefficient."));
    for(const TCHAR* K:{TEXT("runoff_fraction"),TEXT("coastal_retention_fraction"),TEXT("receiver_drop_fraction"),TEXT("lake_center_u"),TEXT("lake_center_v"),TEXT("lake_radius_fraction")})
        if(Recipe->GetNumberField(K)>1) return Fail(TEXT("Regional fraction exceeds unity."));
    if(Recipe->GetNumberField(TEXT("rain_m_per_year"))>10||Recipe->GetNumberField(TEXT("erosion_m_per_year"))>1
        ||Recipe->GetNumberField(TEXT("discharge_reference_m3_s"))<=0||Recipe->GetNumberField(TEXT("max_ground_change_m"))<=0)
        return Fail(TEXT("Regional process coefficient exceeds supported bounds."));
    if(!Str(Recipe,TEXT("schema_version"),Name)||Name!=Schema||!Str(Recipe,TEXT("model_version"),Name)||Name!=Model)
        return Fail(TEXT("Regional recipe version mismatches envelope."));
    for(const TCHAR* K:{TEXT("core_version"),TEXT("ground_rule"),TEXT("routing_rule"),TEXT("rim_rule"),TEXT("lake_deposition_rule"),TEXT("integrator")})
        if(!Str(Recipe,K,Name)) return Fail(TEXT("Missing regional coefficient provenance."));
    Obj RecipeParent,Selected; const Arr* Inflows;
    if(!Num(Recipe,TEXT("sediment_porosity"),V)||V!=0||!Num(Recipe,TEXT("ledger_relative_tolerance"),V)||V!=2e-12
        ||!Num(Recipe,TEXT("max_internal_steps"),V)||V!=4096||!Num(Recipe,TEXT("max_node_work"),V)||V!=20000000
        ||!Num(Recipe,TEXT("seconds_per_year"),V)||V!=31557600||!Num(Recipe,TEXT("epoch_index"),V)||V!=R.ParentSnapshot
        ||!Num(Recipe,TEXT("source_cell"),V)||V!=R.SourceCell||!Str(Recipe,TEXT("parent_recipe_id"),Name)||Name!=R.ParentRecipeId
        ||!Object(Recipe,TEXT("parent_recipe"),RecipeParent)||!EqualObject(RecipeParent,R.ParentRecipe)
        ||!Object(Recipe,TEXT("selected_parent_cell"),Selected)||!Num(Selected,TEXT("id"),V)||V!=R.SourceCell
        ||!Num(Selected,TEXT("plate_id"),V)||V!=R.Source.Plate||!Num(Selected,TEXT("dominant_packet_id"),V)||V!=R.Source.DominantPacketId
        ||!Num(Selected,TEXT("continental_fraction"),V)||!Near(V,R.Source.ContinentalFraction)
        ||!Num(Selected,TEXT("thickness_m"),V)||!Near(V,R.Source.ThicknessM)||!Num(Selected,TEXT("mean_age_myr"),V)||!Near(V,R.Source.AgeMyr)
        ||!Array(Recipe,TEXT("inflows"),Inflows)||!Inflows->IsEmpty()) return Fail(TEXT("Regional coefficient or source contract mismatches the native preset request."));
    const TCHAR* UnitNames[]={TEXT("length"),TEXT("area"),TEXT("volume"),TEXT("discharge"),TEXT("elapsed_time"),TEXT("regional_time")};
    const TCHAR* UnitValues[]={TEXT("m"),TEXT("m2"),TEXT("m3"),TEXT("m3/s"),TEXT("s"),TEXT("years")};
    for(int32 I=0;I<6;++I) if(!Str(Units,UnitNames[I],Name)||Name!=UnitValues[I]) return Fail(TEXT("Unsupported regional units."));
    if(!Num(Units,TEXT("seconds_per_year"),V)||V!=31557600.0||!Str(Units,TEXT("flux_semantics"),Name)||!Str(Units,TEXT("diagnostic_semantics"),Name))
        return Fail(TEXT("Missing regional time/flux semantics."));
    if(!Str(Source,TEXT("recipe_id"),Name)||Name!=R.ParentRecipeId||!Str(Source,TEXT("schema_version"),Name)||Name!=TEXT("planet.global.v1")
        ||!Str(Source,TEXT("model_version"),Name)||Name!=TEXT("spherical-fv.v1")||!Object(Source,TEXT("recipe"),ParentRecipe)
        ||!EqualObject(ParentRecipe,R.ParentRecipe)
        ||!Num(Source,TEXT("epoch_index"),V)||V!=R.ParentSnapshot||!Num(Source,TEXT("cell_id"),V)||V!=R.SourceCell
        ||!Num(Source,TEXT("time_myr"),V)||!Near(V,R.ParentTimeMyr)||!Num(Source,TEXT("elapsed_seconds"),V)||!Near(V,R.ParentTimeMyr*31557600000000.0)
        ||!Num(Source,TEXT("plate_id"),V)||V!=R.Source.Plate||!Num(Source,TEXT("dominant_packet_id"),V)||V!=R.Source.DominantPacketId
        ||!Num(Source,TEXT("continental_fraction"),V)||!Near(V,R.Source.ContinentalFraction)
        ||!Num(Source,TEXT("thickness_m"),V)||!Near(V,R.Source.ThicknessM)||!Num(Source,TEXT("mean_age_myr"),V)||!Near(V,R.Source.AgeMyr))
        return Fail(TEXT("Regional parent provenance mismatches the completed global snapshot."));
    auto Data=MakeShared<FRegionRenderData,ESPMode::ThreadSafe>(); Data->RecipeId=Id; Data->Scope=Scope; Data->Request=R;
    if(!Vector(Frame->TryGetField(TEXT("origin_planet_m")),Data->Origin)||!Vector(Frame->TryGetField(TEXT("east_unit")),Data->East)
        ||!Vector(Frame->TryGetField(TEXT("north_unit")),Data->North)||!Vector(Frame->TryGetField(TEXT("up_unit")),Data->Up)
        ||!Data->Origin.Equals(R.SourceDirection*R.ParentRadiusM,1e-5)||!Data->Up.Equals(R.SourceDirection,1e-8)
        ||!Near(Data->East.SquaredLength(),1)||!Near(Data->North.SquaredLength(),1)||!Near(Data->Up.SquaredLength(),1)
        ||!FVector::CrossProduct(Data->East,Data->North).Equals(Data->Up,1e-8)
        ||FMath::Abs(FVector::DotProduct(Data->East,Data->North))>1e-8
        ||!Str(Frame,TEXT("height_datum"),Name)||Name!=TEXT("local tangent plane")
        ||!Num(Frame,TEXT("planar_radial_offset_bound_m"),Data->PlanarOffsetBoundM)||Data->PlanarOffsetBoundM<0)
        return Fail(TEXT("Invalid regional tangent frame."));
    const Arr *XY,*Triangles,*Boundary,*Mask,*Snapshots,*Events;
    TArray<double> Base;
    if(!Num(Grid,TEXT("resolution"),V)||V!=N||!Num(Grid,TEXT("node_count"),V)||V!=Count
        ||!Array(Grid,TEXT("positions_xy_m"),XY)||XY->Num()!=Count||!Array(Grid,TEXT("triangles"),Triangles)||Triangles->Num()!=TriangleCount
        ||!Values(Grid,TEXT("node_area_m2"),Count,Data->NodeAreas)||!Values(Grid,TEXT("base_z_m"),Count,Base)
        ||!Array(Grid,TEXT("boundary_type"),Boundary)||Boundary->Num()!=Count||!Array(Grid,TEXT("authored_lake_mask"),Mask)||Mask->Num()!=Count
        ||!Num(Grid,TEXT("sea_level_m"),Data->SeaLevelM)||!Array(Document,TEXT("snapshots"),Snapshots)||Snapshots->Num()!=R.Steps+1
        ||!Array(Document,TEXT("events"),Events)||Events->Num()>16384) return Fail(TEXT("Invalid regional grid or history counts."));
    const double Spacing=R.WidthM/N;
    TArray<FString> BoundaryTypes; TArray<bool> LakeMask; bool HasLake=false;
    for(int32 I=0;I<Count;++I)
    {
        const Arr* P=nullptr; double X,Y;
        if(!(*XY)[I]->TryGetArray(P)||!P||P->Num()!=2||!Scalar((*P)[0],X)||!Scalar((*P)[1],Y)
            ||!Near(X,-R.WidthM*0.5+(I%Side)*Spacing)||!Near(Y,-R.WidthM*0.5+(I/Side)*Spacing)
            ||Data->NodeAreas[I]<=0||(*Boundary)[I]->Type!=EJson::String||(*Mask)[I]->Type!=EJson::Boolean)
            return Fail(TEXT("Invalid regional node coordinates, areas or metadata."));
        Name=(*Boundary)[I]->AsString(); if(Name!=TEXT("interior")&&Name!=TEXT("closed")&&Name!=TEXT("ocean")) return Fail(TEXT("Unknown boundary classification."));
        Data->XY.Emplace(X,Y); BoundaryTypes.Add(Name); LakeMask.Add((*Mask)[I]->AsBool()); HasLake|=LakeMask.Last();
    }
    TArray<double> ExpectedAreas; ExpectedAreas.Init(0.0,Count); TSet<uint64> Edges; TMultiMap<uint64,int32> EdgeTriangles;
    for(int32 I=0;I<TriangleCount;++I)
    {
        const int32 Q=I/2,A=(Q/N)*Side+(Q%N),B=A+1,C=A+Side,D=C+1;
        const int32 Expected[3]={A,I%2==0?B:D,I%2==0?D:C};
        const Arr* T=nullptr;
        if(!(*Triangles)[I]->TryGetArray(T)||!T||T->Num()!=3) return Fail(TEXT("Malformed regional triangle."));
        for(int32 K=0;K<3;++K) { int32 J; if(!Int((*T)[K],0,Count-1,J)||J!=Expected[K]) return Fail(TEXT("Regional triangulation differs from the authoritative diagonals.")); Data->Triangles.Add(J); ExpectedAreas[J]+=Spacing*Spacing/6.0; }
        for(int32 K=0;K<3;++K) EdgeTriangles.Add(Edge(Expected[K],Expected[(K+1)%3]),I);
        Edges.Add(Edge(Expected[0],Expected[1])); Edges.Add(Edge(Expected[1],Expected[2])); Edges.Add(Edge(Expected[2],Expected[0]));
    }
    for(int32 I=0;I<Count;++I) if(!Near(ExpectedAreas[I],Data->NodeAreas[I])) return Fail(TEXT("Node areas differ from triangle dual areas."));
    int64 TotalInternalSteps=0;
    double InitialWater=0,InitialRock=0,InitialSediment=0;
    for(int32 S=0;S<Snapshots->Num();++S)
    {
        if((*Snapshots)[S]->Type!=EJson::Object) return Fail(TEXT("Invalid regional snapshot."));
        Obj Snapshot=(*Snapshots)[S]->AsObject(),WaterLedger,SolidLedger,Diagnostics,Lake;
        FRegionSnapshot Out; TArray<double> Bedrock,Routing,Drainage,SedimentFlux; TArray<int32> Rank,LakeId;
        if(!Num(Snapshot,TEXT("index"),V)||V!=S||!Num(Snapshot,TEXT("time_years"),Out.Years)||!Near(Out.Years,S*R.DtYears)
            ||!Num(Snapshot,TEXT("elapsed_seconds"),Out.Seconds)||!Near(Out.Seconds,Out.Years*31557600.0)
            ||!Values(Snapshot,TEXT("bedrock_z_m"),Count,Bedrock)||!Values(Snapshot,TEXT("sediment_solid_m3"),Count,Out.Sediment)
            ||!Values(Snapshot,TEXT("ground_z_m"),Count,Out.GroundZ)||!Values(Snapshot,TEXT("routing_z_m"),Count,Routing)
            ||!Values(Snapshot,TEXT("drainage_area_m2"),Count,Drainage)||!Values(Snapshot,TEXT("discharge_m3_s"),Count,Out.Discharge)
            ||!Values(Snapshot,TEXT("sediment_flux_m3_s"),Count,SedimentFlux)||!Values(Snapshot,TEXT("water_depth_m"),Count,Out.WaterDepth)
            ||!Indices(Snapshot,TEXT("routing_rank"),Count,0,Count-1,Rank)||!Indices(Snapshot,TEXT("receiver_id"),Count,-2,Count-1,Out.Receiver)
            ||!Indices(Snapshot,TEXT("lake_id"),Count,-1,0,LakeId)||!Object(Snapshot,TEXT("water_ledger"),WaterLedger)
            ||!Object(Snapshot,TEXT("solid_ledger"),SolidLedger)||!Object(Snapshot,TEXT("diagnostics"),Diagnostics)) return Fail(TEXT("Invalid regional snapshot fields or types."));
        const auto LakeValue=Snapshot->TryGetField(TEXT("lake"));
        if(!LakeValue||(HasLake?LakeValue->Type!=EJson::Object:LakeValue->Type!=EJson::Null)) return Fail(TEXT("Reservoir presence mismatches mask."));
        int32 Spill=-1; bool Closed=false; double LakeLevel=0,Storage=0,Capacity=0,SpillZ=0;
        if(HasLake)
        {
            Lake=LakeValue->AsObject();
            if(!Num(Lake,TEXT("id"),V)||V!=0||!Num(Lake,TEXT("level_m"),LakeLevel)||!Num(Lake,TEXT("stored_water_m3"),Storage)||Storage<0
                ||!Num(Lake,TEXT("capacity_to_spill_m3"),Capacity)||Capacity<0||!Num(Lake,TEXT("spill_z_m"),SpillZ)
                ||!Integer(Lake,TEXT("spill_receiver_id"),-1,Count-1,Spill)||!Lake->HasTypedField<EJson::Boolean>(TEXT("is_closed"))) return Fail(TEXT("Invalid reservoir state."));
            Closed=Lake->GetBoolField(TEXT("is_closed")); Out.Lake=Lake;
        }
        double LakeVolume=0,ExpectedCapacity=0; long double PresentRock=0,PresentSediment=0;
        TSet<int32> Ranks;
        for(int32 I=0;I<Count;++I)
        {
            const int32 Receiver=Out.Receiver[I];
            if(Ranks.Contains(Rank[I])||Bedrock[I]<Base[I]-1e-7||Out.Sediment[I]<0||Out.Discharge[I]<0||Drainage[I]<0||SedimentFlux[I]<0||Out.WaterDepth[I]<0
                ||!Near(Out.GroundZ[I],Bedrock[I]+Out.Sediment[I]/Data->NodeAreas[I])||Routing[I]<Out.GroundZ[I]-1e-7
                ||!FMath::IsFinite(static_cast<float>(Out.GroundZ[I]*100.0))||!FMath::IsFinite(static_cast<float>((Out.GroundZ[I]+Out.WaterDepth[I])*100.0))
                ||LakeId[I]!=(LakeMask[I]?0:-1)||(LakeMask[I]?Receiver!=-2:Receiver==-2)) return Fail(TEXT("Invalid physical ground, rank, material or water state."));
            Ranks.Add(Rank[I]);
            PresentRock+=static_cast<long double>(Data->NodeAreas[I])*(Bedrock[I]-Base[I]); PresentSediment+=Out.Sediment[I];
            if(!LakeMask[I]&&!Near(Out.WaterDepth[I],BoundaryTypes[I]==TEXT("ocean")?FMath::Max(Data->SeaLevelM-Out.GroundZ[I],0.0):0.0))
                return Fail(TEXT("Non-lake depth is inconsistent with explicit ocean boundary storage."));
            if(LakeMask[I]) ExpectedCapacity+=Data->NodeAreas[I]*FMath::Max(SpillZ-Out.GroundZ[I],0.0);
            if(Receiver>=0 && (!Edges.Contains(Edge(I,Receiver))||!(Routing[Receiver]<Routing[I]||(Routing[Receiver]==Routing[I]&&Rank[Receiver]<Rank[I]))))
                return Fail(TEXT("Receiver is not a descending authoritative edge."));
            if(Receiver==-1&&BoundaryTypes[I]!=TEXT("ocean")) return Fail(TEXT("Water exports through a non-ocean node."));
            if(LakeMask[I]) { if(!Near(Out.WaterDepth[I],FMath::Max(LakeLevel-Out.GroundZ[I],0.0))) return Fail(TEXT("Lake depth mismatches physical ground/level.")); LakeVolume+=Out.WaterDepth[I]*Data->NodeAreas[I]; }
            Data->MinimumElevation=FMath::Min(Data->MinimumElevation,Out.GroundZ[I]); Data->MaximumElevation=FMath::Max(Data->MaximumElevation,Out.GroundZ[I]);
            Data->MaximumDischarge=FMath::Max(Data->MaximumDischarge,Out.Discharge[I]); Data->MaximumSedimentThickness=FMath::Max(Data->MaximumSedimentThickness,Out.Sediment[I]/Data->NodeAreas[I]);
            Out.GroundVertices.Emplace(Data->XY[I].X*100.0,-Data->XY[I].Y*100.0,Out.GroundZ[I]*100.0);
        }
        if(HasLake&&(!Near(LakeVolume,Storage)||!Near(ExpectedCapacity,Capacity)||Storage>Capacity+1e-8*FMath::Max(Capacity,1.0)||(Closed&&Spill!=-1))) return Fail(TEXT("Discrete reservoir storage mismatches lake depths."));
        if(HasLake&&!Closed&&Spill>=0)
        {
            int32 I=Spill,Visits=0;
            while(I>=0&&Visits++<Count) I=Out.Receiver[I];
            if(I!=-1||Visits>Count) return Fail(TEXT("Reservoir spill does not terminate at the external ocean."));
        }
        for(const TCHAR* K:{TEXT("initial_storage_m3"),TEXT("precipitation_m3"),TEXT("boundary_inflow_m3"),TEXT("infiltration_export_m3"),TEXT("ocean_export_m3"),TEXT("present_storage_m3"),TEXT("residual_m3")}) if(!Num(WaterLedger,K,V)||(FCString::Strcmp(K,TEXT("residual_m3"))!=0&&V<0)) return Fail(TEXT("Invalid water ledger."));
        for(const TCHAR* K:{TEXT("initial_bedrock_m3"),TEXT("initial_sediment_m3"),TEXT("boundary_inflow_m3"),TEXT("export_m3"),TEXT("present_bedrock_m3"),TEXT("present_sediment_m3"),TEXT("residual_m3"),TEXT("bedrock_eroded_m3"),TEXT("sediment_reentrained_m3"),TEXT("deposited_m3")}) if(!Num(SolidLedger,K,V)||(FCString::Strcmp(K,TEXT("residual_m3"))!=0&&V<0)) return Fail(TEXT("Invalid solid ledger."));
        for(const TCHAR* K:{TEXT("internal_steps"),TEXT("routing_changed_nodes"),TEXT("max_routing_raise_m"),TEXT("routing_fill_equivalent_m3"),TEXT("max_ground_change_m"),TEXT("lake_spill_m3"),TEXT("lake_displacement_spill_m3"),TEXT("stability_limited_steps"),TEXT("max_water_residual_m3"),TEXT("max_solid_residual_m3")}) if(!Num(Diagnostics,K,V)||V<0) return Fail(TEXT("Invalid regional diagnostics."));
        int32 Work,Changed,Limited;
        if(!Integer(Diagnostics,TEXT("internal_steps"),0,4096,Work)||!Integer(Diagnostics,TEXT("routing_changed_nodes"),0,Count*Work,Changed)
            ||!Integer(Diagnostics,TEXT("stability_limited_steps"),0,4096,Limited)) return Fail(TEXT("Regional diagnostics exceed work bounds."));
        TotalInternalSteps+=Work+Limited;
        if(TotalInternalSteps>4096||TotalInternalSteps*Count>20000000) return Fail(TEXT("Regional cumulative work exceeds budget."));
        const auto W=[&](const TCHAR* K) { return WaterLedger->GetNumberField(K); };
        const auto L=[&](const TCHAR* K) { return SolidLedger->GetNumberField(K); };
        const double WaterInput=W(TEXT("initial_storage_m3"))+W(TEXT("precipitation_m3"))+W(TEXT("boundary_inflow_m3"));
        const double SolidInput=L(TEXT("initial_bedrock_m3"))+L(TEXT("initial_sediment_m3"))+L(TEXT("boundary_inflow_m3"));
        const double WaterResidual=WaterInput-W(TEXT("infiltration_export_m3"))-W(TEXT("ocean_export_m3"))-W(TEXT("present_storage_m3"));
        const double SolidResidual=SolidInput-L(TEXT("export_m3"))-L(TEXT("present_bedrock_m3"))-L(TEXT("present_sediment_m3"));
        const double WT=2e-12*FMath::Max(1.0,WaterInput),ST=2e-12*FMath::Max(1.0,SolidInput);
        if(S==0) { InitialWater=Storage; InitialRock=static_cast<double>(PresentRock); InitialSediment=static_cast<double>(PresentSediment); }
        if(!FMath::IsFinite(WaterInput)||!FMath::IsFinite(SolidInput)||!FMath::IsFinite(WaterResidual)||!FMath::IsFinite(SolidResidual)
            ||!Near(W(TEXT("initial_storage_m3")),InitialWater,2e-12)||!Near(L(TEXT("initial_bedrock_m3")),InitialRock,2e-12)
            ||!Near(L(TEXT("initial_sediment_m3")),InitialSediment,2e-12)||!Near(W(TEXT("present_storage_m3")),Storage,2e-12)
            ||!Near(L(TEXT("present_bedrock_m3")),static_cast<double>(PresentRock),2e-12)||!Near(L(TEXT("present_sediment_m3")),static_cast<double>(PresentSediment),2e-12)
            ||FMath::Abs(W(TEXT("residual_m3"))-WaterResidual)>WT||FMath::Abs(L(TEXT("residual_m3"))-SolidResidual)>ST
            ||FMath::Abs(WaterResidual)>WT||FMath::Abs(SolidResidual)>ST)
            return Fail(TEXT("Regional recorded ledgers do not close against physical inventories."));
        Out.WaterLedger=WaterLedger; Out.SolidLedger=SolidLedger; Out.Diagnostics=Diagnostics;
        Out.GroundNormals.Init(FVector::ZeroVector,Count);
        const auto WaterPolygon=[&](const TArray<FVector>& Polygon,int32& TriangleCounter)
        {
            if(Polygon.Num()<3) return;
            for(int32 K=1;K+1<Polygon.Num();++K)
            {
                if(FVector::CrossProduct(Polygon[K]-Polygon[0],Polygon[K+1]-Polygon[0]).SquaredLength()<1e-8) continue;
                const int32 Start=Out.Water.Vertices.Num();
                Out.Water.Vertices.Append({Polygon[0],Polygon[K],Polygon[K+1]});
                Out.Water.Triangles.Append({Start,Start+1,Start+2});
                for(int32 J=0;J<3;++J) { Out.Water.Normals.Add(FVector::UpVector); Out.Water.Colors.Add(FLinearColor(0.025f,0.22f,0.49f)); }
                ++TriangleCounter;
            }
        };
        for(int32 I=0;I<Data->Triangles.Num();I+=3)
        {
            const int32 A=Data->Triangles[I],B=Data->Triangles[I+1],C=Data->Triangles[I+2];
            const FVector Normal=-FVector::CrossProduct(Out.GroundVertices[B]-Out.GroundVertices[A],Out.GroundVertices[C]-Out.GroundVertices[A]);
            Out.GroundNormals[A]+=Normal;Out.GroundNormals[B]+=Normal;Out.GroundNormals[C]+=Normal;
            if(LakeId[A]==0&&LakeId[B]==0&&LakeId[C]==0&&Out.WaterDepth[A]>0&&Out.WaterDepth[B]>0&&Out.WaterDepth[C]>0)
            {
                TArray<FVector> Polygon;
                for(int32 Node:{A,B,C}) Polygon.Emplace(Out.GroundVertices[Node].X,Out.GroundVertices[Node].Y,(Out.GroundZ[Node]+Out.WaterDepth[Node])*100);
                WaterPolygon(Polygon,Out.LakeTriangles);
            }
            else if(LakeId[A]==-1&&LakeId[B]==-1&&LakeId[C]==-1
                &&(BoundaryTypes[A]==TEXT("ocean")||BoundaryTypes[B]==TEXT("ocean")||BoundaryTypes[C]==TEXT("ocean")))
            {
                // Clip only an actual triangle incident to the declared ocean.
                // Keep its native winding and footprint, then put the supported
                // polygon at sea level. This is external ocean, not lake storage.
                const double Level=Data->SeaLevelM*100.0;
                const TArray<FVector> Face={Out.GroundVertices[A],Out.GroundVertices[B],Out.GroundVertices[C]};
                TArray<FVector> Polygon;
                for(int32 K=0;K<3;++K)
                {
                    const FVector P=Face[K],Q=Face[(K+1)%3];
                    const bool InsideP=P.Z<Level,InsideQ=Q.Z<Level;
                    if(InsideP) Polygon.Emplace(P.X,P.Y,Level);
                    if(InsideP!=InsideQ)
                    {
                        const FVector Crossing=FMath::Lerp(P,Q,(Level-P.Z)/(Q.Z-P.Z));
                        Polygon.Emplace(Crossing.X,Crossing.Y,Level);
                    }
                }
                WaterPolygon(Polygon,Out.CoastalTriangles);
            }
        }
        for(FVector& Normal:Out.GroundNormals) Normal.Normalize();
        // One narrow opaque connectivity ribbon per ordinary wet receiver edge.
        // Its width is a display convention, not a physical channel width.
        for(int32 I=0;I<Count;++I) if(Out.Receiver[I]>=0&&Out.Discharge[I]>0)
        {
            TArray<int32> Incident; EdgeTriangles.MultiFind(Edge(I,Out.Receiver[I]),Incident);
            Incident.Sort();
            for(int32 Triangle:Incident)
            {
                int32 A=INDEX_NONE,B=INDEX_NONE,C=INDEX_NONE;
                for(int32 K=0;K<3;++K)
                {
                    int32 X=Data->Triangles[Triangle*3+K],Y=Data->Triangles[Triangle*3+(K+1)%3];
                    if(Edge(X,Y)==Edge(I,Out.Receiver[I])) { A=X; B=Y; C=Data->Triangles[Triangle*3+(K+2)%3]; break; }
                }
                const FVector P=Out.GroundVertices[A],Q=Out.GroundVertices[B],Rim=Out.GroundVertices[C];
                const FVector Normal=-FVector::CrossProduct(Q-P,Rim-P).GetSafeNormal();
                // Both half ribbons remain in incident triangle planes. A 0.5 m
                // normal lift prevents fighting; width is 2.5% of that face.
                const FVector Lift=Normal*50.0;
                const int32 BaseIndex=Out.Flow.Vertices.Num();
                Out.Flow.Vertices.Append({P+Lift,Q+Lift,FMath::Lerp(Q,Rim,0.025)+Lift,FMath::Lerp(P,Rim,0.025)+Lift});
                Out.Flow.Triangles.Append({BaseIndex,BaseIndex+1,BaseIndex+2,BaseIndex,BaseIndex+2,BaseIndex+3});
                for(int32 K=0;K<4;++K) { Out.Flow.Normals.Add(Normal); Out.Flow.Colors.Add(FLinearColor(0.025f,0.35f,0.80f)); }
            }
            ++Out.FlowSegments;
        }
        Data->Snapshots.Add(MoveTemp(Out));
    }
    for(const auto& EventValue:*Events)
    {
        if(EventValue->Type!=EJson::Object) return Fail(TEXT("Invalid regional event."));
        Obj Event=EventValue->AsObject(); int32 Node; double Start,End;
        if(!Str(Event,TEXT("kind"),Name)||(Name!=TEXT("lake_filled")&&Name!=TEXT("lake_spilled")&&Name!=TEXT("lake_displacement_spill")&&Name!=TEXT("material_exhausted"))
            ||!Integer(Event,TEXT("node_id"),-1,Count-1,Node)||!Num(Event,TEXT("start_elapsed_seconds"),Start)||!Num(Event,TEXT("end_elapsed_seconds"),End)
            ||Start<0||End<Start||End>R.Steps*R.DtYears*31557600.0+1e-3||!Num(Event,TEXT("water_m3"),V)||V<0||!Num(Event,TEXT("solid_m3"),V)||V<0)
            return Fail(TEXT("Invalid regional event fields."));
    }
    for(FRegionSnapshot& S:Data->Snapshots)
        for(int32 I=0;I<Count;++I)
        {
            S.GroundColors[0].Add(Ramp((S.GroundZ[I]-Data->MinimumElevation)/FMath::Max(Data->MaximumElevation-Data->MinimumElevation,1e-12)));
            S.GroundColors[1].Add(Ramp(FMath::Loge(1+S.Discharge[I])/FMath::Max(FMath::Loge(1+Data->MaximumDischarge),1e-12)));
            S.GroundColors[2].Add(Ramp((S.Sediment[I]/Data->NodeAreas[I])/FMath::Max(Data->MaximumSedimentThickness,1e-12)));
        }
    Result=Data; Error.Reset(); return true;
}
