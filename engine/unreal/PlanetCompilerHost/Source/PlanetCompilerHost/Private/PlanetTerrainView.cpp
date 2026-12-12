#include "PlanetTerrainView.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformTime.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "planet/terrain_view.hpp"
#include <exception>

namespace
{
std::array<double,3> Vec(const FVector& V){return {V.X,V.Y,V.Z};}
TArray<TSharedPtr<FJsonValue>> JVec(const std::array<double,3>& V){TArray<TSharedPtr<FJsonValue>> A;for(double X:V)A.Add(MakeShared<FJsonValueNumber>(X));return A;}
TArray<TSharedPtr<FJsonValue>> JKeys(const std::vector<std::string>& V){TArray<TSharedPtr<FJsonValue>> A;for(const auto& K:V)A.Add(MakeShared<FJsonValueString>(UTF8_TO_TCHAR(K.c_str())));return A;}
std::vector<std::string> Keys(const TArray<FString>& V){std::vector<std::string> R;for(const auto& K:V)R.emplace_back(TCHAR_TO_UTF8(*K));return R;}
TSharedRef<FJsonObject> Evaluation(const planet::TerrainViewEvaluation& E)
{
    auto O=MakeShared<FJsonObject>();O->SetArrayField(TEXT("leaf_keys"),JKeys(E.leaf_keys));
    if(E.bound_px)O->SetNumberField(TEXT("bound_px"),*E.bound_px);else O->SetField(TEXT("bound_px"),MakeShared<FJsonValueNull>());
    O->SetStringField(TEXT("worst_leaf"),UTF8_TO_TCHAR(E.worst_leaf.c_str()));O->SetBoolField(TEXT("within_budget"),E.within_budget);O->SetBoolField(TEXT("resolution_limited"),E.resolution_limited);O->SetBoolField(TEXT("pin_satisfied"),E.pin_satisfied);return O;
}
planet::TerrainViewRequest Request(const planet::TerrainViewCatalog& C,const FPlanetTerrainView& V,const FPlanetTerrainViewPolicy& P,const TArray<FString>& Previous)
{
    planet::TerrainViewRequest R;R.source_id=C.source_id();R.view.position_m=Vec(V.Position);R.view.right=Vec(V.Right);R.view.up=Vec(V.Up);R.view.forward=Vec(V.Forward);
    R.view.viewport_width=V.Width;R.view.viewport_height=V.Height;R.view.focal_x_px=V.FocalX;R.view.focal_y_px=V.FocalY;R.view.principal_x_px=V.PrincipalX;R.view.principal_y_px=V.PrincipalY;R.view.near_m=V.NearM;
    R.policy.target_error_px=P.Target;R.policy.merge_ratio=P.Merge;R.policy.pin_radius_m=P.Pin;R.policy.previous_leaf_keys=Keys(Previous);if(!Previous.IsEmpty())R.policy.previous_source_id=C.source_id();return R;
}
}
class FPlanetTerrainViewCatalog
{
public:
    explicit FPlanetTerrainViewCatalog(planet::TerrainViewCatalog In,FString Source):Core(MoveTemp(In)),SourceTransfer(MoveTemp(Source)),Document(MakeShared<FJsonObject>())
    {
        Document->SetStringField(TEXT("source_id"),UTF8_TO_TCHAR(Core.source_id().c_str()));Document->SetStringField(TEXT("source_transfer"),SourceTransfer);TArray<TSharedPtr<FJsonValue>> Tiles,Hierarchy;
        for(const auto& T:Core.tiles())
        {
            auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("key"),UTF8_TO_TCHAR(T.key.c_str()));O->SetArrayField(TEXT("source_min_m"),JVec(T.source_min_m));O->SetArrayField(TEXT("source_max_m"),JVec(T.source_max_m));O->SetArrayField(TEXT("upload_error_m"),JVec(T.upload_error_m));O->SetArrayField(TEXT("quantization_pad_m"),JVec(T.quantization_pad_m));O->SetArrayField(TEXT("upload_bound_m"),JVec(T.upload_bound_m));O->SetArrayField(TEXT("expanded_min_m"),JVec(T.expanded_min_m));O->SetArrayField(TEXT("expanded_max_m"),JVec(T.expanded_max_m));Tiles.Add(MakeShared<FJsonValueObject>(O));
        }
        for(const auto& T:Core.hierarchy())
        {
            auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("key"),UTF8_TO_TCHAR(T.key.c_str()));O->SetNumberField(TEXT("level"),T.level);O->SetNumberField(TEXT("x"),T.x);O->SetNumberField(TEXT("y"),T.y);O->SetNumberField(TEXT("span"),T.span);O->SetNumberField(TEXT("max_error_m"),T.max_error_m);TArray<TSharedPtr<FJsonValue>> Errors;for(double X:T.mask_error_m)Errors.Add(MakeShared<FJsonValueNumber>(X));O->SetArrayField(TEXT("mask_error_m"),Errors);Hierarchy.Add(MakeShared<FJsonValueObject>(O));
        }
        Document->SetArrayField(TEXT("catalog"),Tiles);Document->SetArrayField(TEXT("hierarchy"),Hierarchy);
    }
    const planet::TerrainViewCatalog Core;
    const FString SourceTransfer;
    const TSharedRef<FJsonObject> Document;
};

bool CreateTerrainViewCatalog(const FTerrainRequest& Source,TSharedPtr<const FPlanetTerrainViewCatalog,ESPMode::ThreadSafe>& Out,FString& Error)
{
    Out.Reset();try{const FString Text=TerrainSourceText(Source);auto C=planet::prepare_terrain_view_catalog(planet::parse_terrain_source(TCHAR_TO_UTF8(*Text)));Out=MakeShared<FPlanetTerrainViewCatalog,ESPMode::ThreadSafe>(MoveTemp(C),Text);Error.Reset();return true;}catch(const std::exception& E){Error=UTF8_TO_TCHAR(E.what());return false;}
}
bool PlanTerrainView(const FPlanetTerrainViewCatalog& C,const FPlanetTerrainView& V,const FPlanetTerrainViewPolicy& P,const TArray<FString>& Previous,FPlanetTerrainViewPlan& Out,FString& Error)
{
    Out={};try{const auto R=Request(C.Core,V,P,Previous);const auto D=planet::select_terrain_view(C.Core,R);for(const auto& K:D.selection.leaf_keys)Out.Keys.Add(UTF8_TO_TCHAR(K.c_str()));Out.Id=UTF8_TO_TCHAR(D.plan_id.c_str());Out.Transfer=UTF8_TO_TCHAR(planet::terrain_view_request_text(C.Core,R).c_str());Out.Evaluation=Evaluation(D.selection);Error.Reset();return true;}catch(const std::exception& E){Error=UTF8_TO_TCHAR(E.what());return false;}
}
bool EvaluateTerrainView(const FPlanetTerrainViewCatalog& C,const FPlanetTerrainView& V,const FPlanetTerrainViewPolicy& P,const TArray<FString>& K,TSharedPtr<FJsonObject>& Out,FString& Error)
{
    Out.Reset();try{Out=Evaluation(planet::evaluate_terrain_view(C.Core,Request(C.Core,V,P,K),Keys(K)));Error.Reset();return true;}catch(const std::exception& E){Error=UTF8_TO_TCHAR(E.what());return false;}
}
bool ValidateTerrainViewOutput(const FString& Output,const FString& Transfer,const FTerrainRequest& R,const FPlanetTerrainViewCatalog& C,TSharedPtr<const FTerrainData,ESPMode::ThreadSafe>& Out,FString& Error,const std::atomic<bool>* Cancel,double Deadline)
{
    Out.Reset();const auto Interrupted=[&](){return (Cancel&&Cancel->load())||(Deadline>0&&FPlatformTime::Seconds()>Deadline);};if(Interrupted())return false;
    try
    {
        const auto Request=planet::parse_terrain_view_request(C.Core,TCHAR_TO_UTF8(*Transfer));
        const auto Plan=planet::build_terrain_view(C.Core,Request);if(Interrupted())return false;
        const FString Expected=FString(UTF8_TO_TCHAR(planet::terrain_view_plan_json(Plan).c_str()))+TEXT("\n");
        if(Interrupted()||Expected!=Output){Error=TEXT("View output differs from the complete canonical source, plan, bounds or geometry.");return false;}
        TSharedPtr<FJsonObject> Document;const TSharedPtr<FJsonObject>* Terrain=nullptr;
        if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Output),Document)||!Document->TryGetObjectField(TEXT("terrain"),Terrain)||!Terrain)return false;
        return PrepareTerrain(*Terrain,R,Out,Error,Cancel,Deadline);
    }
    catch(const std::exception& E){Error=UTF8_TO_TCHAR(E.what());return false;}
}
TSharedRef<FJsonObject> TerrainViewJson(const FPlanetTerrainView& V)
{
    auto O=MakeShared<FJsonObject>();O->SetArrayField(TEXT("position_m"),JVec(Vec(V.Position)));O->SetArrayField(TEXT("right"),JVec(Vec(V.Right)));O->SetArrayField(TEXT("up"),JVec(Vec(V.Up)));O->SetArrayField(TEXT("forward"),JVec(Vec(V.Forward)));O->SetNumberField(TEXT("viewport_width"),V.Width);O->SetNumberField(TEXT("viewport_height"),V.Height);O->SetNumberField(TEXT("focal_x_px"),V.FocalX);O->SetNumberField(TEXT("focal_y_px"),V.FocalY);O->SetNumberField(TEXT("principal_x_px"),V.PrincipalX);O->SetNumberField(TEXT("principal_y_px"),V.PrincipalY);O->SetNumberField(TEXT("near_m"),V.NearM);return O;
}
TSharedRef<FJsonObject> TerrainPolicyJson(const FPlanetTerrainViewPolicy& P)
{auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("target_error_px"),P.Target);O->SetNumberField(TEXT("merge_ratio"),P.Merge);O->SetNumberField(TEXT("pin_radius_m"),P.Pin);return O;}
TSharedRef<FJsonObject> TerrainViewCatalogJson(const FPlanetTerrainViewCatalog& C){return C.Document;}
