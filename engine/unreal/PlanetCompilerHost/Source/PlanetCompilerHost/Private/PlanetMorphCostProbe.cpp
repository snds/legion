#include "PlanetScaleTools.h"
#include "PlanetCollisionComponent.h"
#include "PlanetPreparedCollision.h"
#include "planet/scale_morph.hpp"
#include "Async/Async.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include <memory>
#include <stop_token>
#include <map>

namespace {
namespace S=planet::scale;
struct FPrepared {
    bool Ready=false,Retire=false;
    S::MorphRetirement Retirement;
    FString Error;
    double PreparationMs=0,PhysicsPreparationMs=0,PlanPreparationMs=0;
    uint64 UploadPlanBytes=0,ColorPlanBytes=0;
    std::vector<double> GeometryMs,ColorMs,PhysicsMs;
    std::vector<std::vector<Chaos::FTriangleMeshImplicitObjectPtr>> Shapes;
    std::vector<S::MorphUpload> Frames;
    std::vector<S::MorphColorUpload> Colors;
    uint64 CheckedColors=0;
};
struct FCostProbe {
    std::stop_source Stop;
    TFuture<std::shared_ptr<FPrepared>> Future;
    std::shared_ptr<FPrepared> Data;
    TWeakObjectPtr<AActor> Actor;
    TArray<TWeakObjectPtr<UPlanetCollisionComponent>> Components,Pending;
    TArray<int32> PendingCreations;
    TArray<int32> Creations;
    TSharedPtr<FJsonObject> Result,Sample;
    TArray<TSharedPtr<FJsonValue>> Samples,Traces;
    FString State=TEXT("preparing");
    double Started=0,UpdateMs=0,ConversionMs=0;
    int32 Next=0,Frame=0;
    bool FailCompactCook=false,CancelCompactCook=false;
};
TUniquePtr<FCostProbe> Cost;
FVector Native(S::Vec V){return FVector(V.x*100,V.y*100,V.z*100);}
TArray<TSharedPtr<FJsonValue>> Vec(FVector P){return {MakeShared<FJsonValueNumber>(P.X),MakeShared<FJsonValueNumber>(P.Y),MakeShared<FJsonValueNumber>(P.Z)};}
FString Json(const TSharedPtr<FJsonObject>& O){FString Text;auto Writer=TJsonWriterFactory<>::Create(&Text);FJsonSerializer::Serialize(O.ToSharedRef(),Writer);return Text;}
void Cleanup(){
    if(Cost->Actor.IsValid()){auto* Actor=Cost->Actor.Get();Actor->GetWorld()->EditorDestroyActor(Actor,false);Cost->Actor.Reset();}
    bool Removed=true;for(auto C:Cost->Components)if(C.IsValid())Removed&=!C->IsRegistered()&&!C->IsPhysicsStateCreated();
    for(auto C:Cost->Pending)if(C.IsValid())Removed&=!C->IsRegistered()&&!C->IsPhysicsStateCreated();
    Cost->Result->SetBoolField(TEXT("cleanup_confirmed"),Removed);Cost->Components.Reset();Cost->Pending.Reset();Cost->Data.reset();
}
FString Summary(){
    auto O=MakeShared<FJsonObject>();O->Values=Cost->Result->Values;TArray<TSharedPtr<FJsonValue>> Rows;
    for(const auto& Value:Cost->Samples){auto Row=MakeShared<FJsonObject>();Row->Values=Value->AsObject()->Values;const int32 Count=Row->GetArrayField(TEXT("traces")).Num();Row->RemoveField(TEXT("traces"));Row->SetNumberField(TEXT("trace_count"),Count);Rows.Add(MakeShared<FJsonValueObject>(Row));}
    O->SetArrayField(TEXT("samples"),Rows);O->RemoveField(TEXT("failed_frame_traces"));
    if(Cost->Result->HasField(TEXT("failed_frame_traces")))O->SetNumberField(TEXT("failed_trace_count"),Cost->Result->GetArrayField(TEXT("failed_frame_traces")).Num());
    return Json(O);
}
FString Finish(const TCHAR* State,const FString& Reason){Cost->Stop.request_stop();Cost->State=State;Cost->Result->SetStringField(TEXT("state"),State);Cost->Result->SetStringField(TEXT("reason"),Reason);Cost->Result->SetArrayField(TEXT("samples"),Cost->Samples);Cleanup();return Summary();}
bool RetainedSurfaceQueryable(){
    if(!Cost->Actor.IsValid()||Cost->Components.IsEmpty()||!Cost->Data)return false;
    const int32 Frame=Cost->Result->HasField(TEXT("compact_endpoint_published"))?5:4;const auto& Patches=Cost->Data->Frames[Frame].patches;if(Cost->Components.Num()!=int32(Patches.size()))return false;
    bool Valid=true;for(auto C:Cost->Components)Valid&=C.IsValid()&&C->CollisionReady&&C->BodyInstance.IsValidBodyInstance()&&C->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block;
    if(!Valid)return false;TArray<TSharedPtr<FJsonValue>> Probes;
    for(int32 I:{0,Cost->Components.Num()/3,Cost->Components.Num()*2/3,Cost->Components.Num()-1}){auto* C=Cost->Components[I].Get();const auto& P=Patches[I];const auto A=P.local_cm[P.indices[0]],B=P.local_cm[P.indices[1]],D=P.local_cm[P.indices[2]];const FVector X(A[0],A[1],A[2]),Y(B[0],B[1],B[2]),Z(D[0],D[1],D[2]);const FVector Centre=Native(P.origin_m)+(X+Y+Z)/3,Normal=FVector::CrossProduct(Y-X,Z-X).GetSafeNormal();FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(PlanetRetirementHold),true);const bool Found=C->GetWorld()->LineTraceSingleByChannel(Hit,Centre+Normal*100,Centre-Normal*100,ECC_Visibility,Params);const bool Owned=Found&&Hit.GetComponent()==C;auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("region"),I);Row->SetBoolField(TEXT("world_owned"),Owned);Row->SetArrayField(TEXT("expected_cm"),Vec(Centre));if(Found)Row->SetArrayField(TEXT("world_cm"),Vec(Hit.ImpactPoint));Probes.Add(MakeShared<FJsonValueObject>(Row));Valid&=Owned&&FVector::Dist(Hit.ImpactPoint,Centre)<=.1;}
    Cost->Result->SetArrayField(TEXT("retained_surface_probes"),Probes);return Valid;
}
FString RetirementFailure(const FString& Reason){
    Cost->Stop.request_stop();for(auto C:Cost->Pending)if(C.IsValid())C->DestroyComponent();Cost->Pending.Reset();Cost->PendingCreations.Reset();
    Cost->State=TEXT("failed");Cost->Result->SetStringField(TEXT("state"),Cost->State);Cost->Result->SetStringField(TEXT("reason"),Reason);Cost->Result->SetArrayField(TEXT("samples"),Cost->Samples);
    const bool Retained=RetainedSurfaceQueryable();
    Cost->Result->SetBoolField(TEXT("old_surface_retained"),Retained);return Summary();
}
FString Status(){
    if(Cost->State==TEXT("completed")||Cost->State==TEXT("failed")||Cost->State==TEXT("cancelled"))return Summary();
    auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("state"),Cost->State);O->SetStringField(TEXT("id"),Cost->Result->GetStringField(TEXT("id")));O->SetNumberField(TEXT("regions_processed"),Cost->Next);O->SetNumberField(TEXT("frame"),Cost->Frame);O->SetNumberField(TEXT("components"),Cost->Components.Num());O->SetNumberField(TEXT("retirement_pending_components"),Cost->Pending.Num());O->SetNumberField(TEXT("owned_components"),Cost->Components.Num()+Cost->Pending.Num());O->SetNumberField(TEXT("running_cooks"),UPlanetCollisionComponent::RunningCooks());return Json(O);
}
TArray<FColor> Colors(const std::vector<std::array<uint8_t,4>>& Values){TArray<FColor> Out;Out.Reserve(Values.size());for(auto C:Values)Out.Emplace(C[0],C[1],C[2],C[3]);return Out;}
TArray<FVector> Positions(const S::MorphUploadPatch& P){TArray<FVector> V;V.Reserve(P.local_cm.size());for(auto F:P.local_cm)V.Emplace(F[0],F[1],F[2]);return V;}
}
bool UPlanetScaleTools::HasMorphCostProbe(){return Cost&&(Cost->State==TEXT("preparing")||Cost->Actor.IsValid()||(Cost->Future.IsValid()&&!Cost->Future.IsReady()));}
FString UPlanetScaleTools::StartScaleMorphCostProbe(bool Retarget,bool Retire,bool FailRetirementCook,bool CancelRetirementCook){
    if((FailRetirementCook||CancelRetirementCook)&&!Retire)return TEXT("{\"error\":\"Retirement fault controls require retirement\"}");
    if(HasMorphPlayback()||HasScaleGlobe()||HasMorphProbe()||HasMorphCostProbe())return TEXT("{\"error\":\"Stop the existing globe or diagnostic first\"}");
    if(Cost&&Cost->Future.IsValid()){if(!Cost->Future.IsReady())return TEXT("{\"error\":\"Previous preparation worker still owns its slot\"}");Cost->Future.Get();}
    if(Cost&&Cost->Actor.IsValid())return TEXT("{\"error\":\"A cost probe is running\"}");
    if(!GEditor||GEditor->PlayWorld||UPlanetCollisionComponent::RunningCooks()!=0)return TEXT("{\"error\":\"Idle editor physics required\"}");
    Cost=MakeUnique<FCostProbe>();Cost->FailCompactCook=FailRetirementCook;Cost->CancelCompactCook=CancelRetirementCook;Cost->Started=FPlatformTime::Seconds();Cost->Result=MakeShared<FJsonObject>();Cost->Result->SetStringField(TEXT("id"),FGuid::NewGuid().ToString());Cost->Result->SetStringField(TEXT("scope"),TEXT("Hidden full-size pole refit cost probe; no atomic frame, shading or smooth-motion acceptance"));
    Cost->Result->SetBoolField(TEXT("retarget_from_float_snapshot"),Retarget);Cost->Result->SetBoolField(TEXT("retirement_requested"),Retire);
    const auto Stop=Cost->Stop.get_token();
    Cost->Future=Async(EAsyncExecution::ThreadPool,[Stop,Retarget,Retire]{
        auto Data=std::make_shared<FPrepared>();const double Started=FPlatformTime::Seconds();
        try{
            auto Camera=[](double Lat,double Lon){auto P=S::position(Lat,Lon,0);auto D=P*(1./S::length(P));return D*(6371000+S::sample(D).height_m+500);};
            if(Stop.stop_requested()){Data->Error=TEXT("cancelled");return Data;}
            const auto Before=S::build(Camera(89.85,0)),After=S::build(Camera(89.80,20));
            auto Common=S::correspond(Before,After,{},Stop);
            // Match the ordinary globe's lighting and non-sRGB byte conversion.
            auto DisplayColors=[](const S::Mesh& Mesh){std::vector<S::MorphColorPatch> Out;for(const auto& P:Mesh.patches){S::MorphColorPatch C;C.indices=P.indices;for(const auto& V:P.vertices){
                const FVector Normal(V.normal.x,V.normal.y,V.normal.z);const float Light=0.45f+0.55f*FMath::Max(0.0,FVector::DotProduct(Normal,FVector(0.3,-0.5,0.8).GetSafeNormal()));
                const FColor Byte=FLinearColor(V.color[0]*Light,V.color[1]*Light,V.color[2]*Light,1).ToFColor(false);C.colors.push_back({Byte.R,Byte.G,Byte.B,Byte.A});}Out.push_back(std::move(C));}return Out;};
            auto BeforeColors=DisplayColors(Before),AfterColors=DisplayColors(After);
            if(Retarget){
                const auto Displayed=S::sample_correspondence(Common,.5,{},Stop);const auto Colors=S::sample_colors(BeforeColors,AfterColors,Common,Displayed,Stop);const auto Snapshot=S::capture_snapshot(Common,Displayed,Stop);
                if(Snapshot.status!=S::MorphStatus::ready||Colors.status!=S::MorphStatus::ready){Data->Error=TEXT("Displayed retarget snapshot rejected");return Data;}
                BeforeColors.clear();for(size_t I=0;I<Snapshot.patches.size();++I)BeforeColors.push_back({Colors.patches[I],Snapshot.patches[I].indices});AfterColors=DisplayColors(Before);
                Common=S::correspond(Snapshot,Before,{},Stop);
            }
            if(Common.status!=S::MorphStatus::ready){Data->Error=UTF8_TO_TCHAR(Common.message.c_str());return Data;}
            const double PlanStarted=FPlatformTime::Seconds();
            // Plans belong to this immutable worker transition; never reuse them for another request.
            const auto UploadPlan=S::prepare_upload(Common,{},Stop);
            if(UploadPlan.status!=S::MorphStatus::ready){Data->Error=UTF8_TO_TCHAR(UploadPlan.message.c_str());return Data;}
            const auto Initial=S::sample_correspondence(UploadPlan,0,{},Stop);
            const auto ColorPlan=S::prepare_colors(BeforeColors,AfterColors,Common,Initial,Stop);
            if(ColorPlan.status!=S::MorphStatus::ready){Data->Error=UTF8_TO_TCHAR(ColorPlan.message.c_str());return Data;}
            Data->PlanPreparationMs=(FPlatformTime::Seconds()-PlanStarted)*1000;
            Data->UploadPlanBytes=UploadPlan.storage_bytes;Data->ColorPlanBytes=ColorPlan.storage_bytes;
            for(double Alpha:{0.,.25,.5,.75,1.}){
                const double GeometryStarted=FPlatformTime::Seconds();
                auto Frame=S::sample_correspondence(UploadPlan,Alpha,{},Stop);
                Data->GeometryMs.push_back((FPlatformTime::Seconds()-GeometryStarted)*1000);
                if(Frame.status!=S::MorphStatus::ready){Data->Error=UTF8_TO_TCHAR(Frame.message.c_str());return Data;}
                const double ColorStarted=FPlatformTime::Seconds();
                auto Colors=S::sample_colors(ColorPlan,Frame,Stop);
                Data->ColorMs.push_back((FPlatformTime::Seconds()-ColorStarted)*1000);
                if(Colors.status!=S::MorphStatus::ready){Data->Error=UTF8_TO_TCHAR(Colors.message.c_str());return Data;}
                Data->Colors.push_back(std::move(Colors));Data->Frames.push_back(std::move(Frame));
            }
            if(Retire){
                const auto& Target=Retarget?Before:After;Data->Retirement=S::assess_retirement(Common,Data->Frames.back(),Data->Colors.back(),Target,AfterColors,Target.camera_m,{},Stop);
                if(Data->Retirement.status!=S::MorphStatus::ready){Data->Error=UTF8_TO_TCHAR(Data->Retirement.message.c_str());return Data;}
                S::MorphUpload Compact;Compact.status=S::MorphStatus::ready;Compact.alpha=1;S::MorphColorUpload CompactColors;CompactColors.status=S::MorphStatus::ready;
                std::map<std::array<int,3>,uint32_t> Shared;
                for(size_t I=0;I<Target.patches.size();++I){if(Stop.stop_requested()){Data->Error=TEXT("cancelled");return Data;}const auto& P=Target.patches[I];S::MorphUploadPatch Upload;Upload.origin_m=P.origin_m;Upload.indices=P.indices;
                    for(const auto& V:P.vertices){Upload.local_cm.push_back({float(V.local_m.x*100),float(V.local_m.y*100),float(V.local_m.z*100)});auto [It,Added]=Shared.try_emplace(V.cube_key,Shared.size());Upload.canonical_vertices.push_back(It->second);}
                    Compact.patches.push_back(std::move(Upload));CompactColors.patches.push_back(AfterColors[I].colors);}
                Data->Frames.push_back(std::move(Compact));Data->Colors.push_back(std::move(CompactColors));Data->Retire=true;
            }
            const double PhysicsStarted=FPlatformTime::Seconds();
            for(const auto& Frame:Data->Frames){const double StateStarted=FPlatformTime::Seconds();std::vector<Chaos::FTriangleMeshImplicitObjectPtr> Shapes;Shapes.reserve(Frame.patches.size());
                for(const auto& Patch:Frame.patches){if(Stop.stop_requested()){Data->Error=TEXT("cancelled");return Data;}
                    TArray<int32> Indices;Indices.Reserve(Patch.indices.size());for(auto I:Patch.indices)Indices.Add(I);
                    auto Shape=PlanetPreparedCollision::Build(Positions(Patch),Indices);if(!Shape){Data->Error=TEXT("Prepared physics shape rejected");return Data;}Shapes.push_back(MoveTemp(Shape));}
                Data->Shapes.push_back(std::move(Shapes));Data->PhysicsMs.push_back((FPlatformTime::Seconds()-StateStarted)*1000);}
            Data->PhysicsPreparationMs=(FPlatformTime::Seconds()-PhysicsStarted)*1000;
            Data->PreparationMs=(FPlatformTime::Seconds()-Started)*1000;Data->Ready=true;
        }catch(const std::exception& Error){Data->Error=UTF8_TO_TCHAR(Error.what());}
        return Data;
    });
    return Status();
}
FString UPlanetScaleTools::GetScaleMorphCostProbeResult(){
    if(!Cost)return TEXT("{\"state\":\"absent\"}");
    if(Cost->State==TEXT("completed")||Cost->State==TEXT("failed")||Cost->State==TEXT("cancelled")){
        if(Cost->Future.IsValid()&&Cost->Future.IsReady())Cost->Future.Get();return Status();}
    if(!GEditor||GEditor->PlayWorld)return Finish(TEXT("failed"),TEXT("Editor lifecycle changed"));
    if(FPlatformTime::Seconds()-Cost->Started>180){if(Cost->Frame==5&&Cost->Data&&Cost->Data->Retire)return RetirementFailure(TEXT("Retirement deadline exceeded"));return Finish(TEXT("failed"),TEXT("Cost probe deadline exceeded"));}
    if(Cost->State==TEXT("preparing")){
        if(!Cost->Future.IsReady())return Status();Cost->Data=Cost->Future.Get();
        if(!Cost->Data->Ready)return Finish(TEXT("failed"),Cost->Data->Error);
        auto* World=GEditor->GetEditorWorldContext().World();if(!World)return Finish(TEXT("failed"),TEXT("No editor world"));
        const bool Dirty=World->GetOutermost()->IsDirty();FActorSpawnParameters P;P.ObjectFlags=RF_Transient|RF_TextExportTransient;P.bTemporaryEditorActor=true;P.bCreateActorPackage=false;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Cost->Actor=World->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,P);if(!Dirty)World->GetOutermost()->SetDirtyFlag(false);
        if(!Cost->Actor.IsValid())return Finish(TEXT("failed"),TEXT("Actor creation failed"));
        Cost->Result->SetNumberField(TEXT("preparation_ms"),Cost->Data->PreparationMs);Cost->Result->SetNumberField(TEXT("physics_preparation_ms"),Cost->Data->PhysicsPreparationMs);Cost->Result->SetNumberField(TEXT("prepared_shapes"),([&]{size_t Count=0;for(const auto& F:Cost->Data->Frames)Count+=F.patches.size();return Count;})());Cost->Result->SetNumberField(TEXT("regions"),Cost->Data->Frames[0].patches.size());
        Cost->Result->SetBoolField(TEXT("compiled_transition_plans"),true);
        Cost->Result->SetNumberField(TEXT("plan_preparation_ms"),Cost->Data->PlanPreparationMs);
        Cost->Result->SetNumberField(TEXT("upload_plan_logical_bytes"),double(Cost->Data->UploadPlanBytes));
        Cost->Result->SetNumberField(TEXT("color_plan_logical_bytes"),double(Cost->Data->ColorPlanBytes));
        TArray<TSharedPtr<FJsonValue>> Preparation;
        for(size_t I=0;I<Cost->Data->PhysicsMs.size();++I){auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("state"),I);Row->SetNumberField(TEXT("alpha"),Cost->Data->Frames[I].alpha);Row->SetBoolField(TEXT("compact_endpoint"),I==5);Row->SetNumberField(TEXT("physics_ms"),Cost->Data->PhysicsMs[I]);
            // Compact conversion uses a different path; do not fabricate sampler timings for it.
            if(I<Cost->Data->GeometryMs.size()){Row->SetNumberField(TEXT("geometry_ms"),Cost->Data->GeometryMs[I]);Row->SetNumberField(TEXT("color_ms"),Cost->Data->ColorMs[I]);}
            Preparation.Add(MakeShared<FJsonValueObject>(Row));}
        Cost->Result->SetArrayField(TEXT("state_preparation"),Preparation);
        uint64 Bytes=0;for(const auto& F:Cost->Data->Frames)for(const auto& Patch:F.patches)Bytes+=Patch.local_cm.size()*sizeof(std::array<float,3>)+(Patch.indices.size()+Patch.canonical_vertices.size())*sizeof(uint32);
        Cost->Result->SetNumberField(TEXT("snapshot_array_bytes"),double(Bytes));if(Cost->Data->Retire){Cost->Result->SetNumberField(TEXT("compact_regions"),Cost->Data->Frames.back().patches.size());Cost->Result->SetNumberField(TEXT("retirement_displacement_m"),Cost->Data->Retirement.maximum_displacement_m);Cost->Result->SetNumberField(TEXT("retirement_near_displacement_m"),Cost->Data->Retirement.maximum_near_displacement_m);Cost->Result->SetNumberField(TEXT("retirement_color_error"),Cost->Data->Retirement.maximum_channel_error);}
        Cost->State=TEXT("cooking");
    }
    if(!Cost->Actor.IsValid())return Finish(TEXT("failed"),TEXT("Probe actor no longer exists"));
    if(Cost->State==TEXT("cooking")){
        const auto& Patches=Cost->Data->Frames[0].patches;
        for(int32 Count=0;Count<4&&Cost->Next<int32(Patches.size())&&UPlanetCollisionComponent::RunningCooks()<4;++Count,++Cost->Next){
            const auto& P=Patches[Cost->Next];auto* Actor=Cost->Actor.Get();auto* C=NewObject<UPlanetCollisionComponent>(Actor,NAME_None,RF_Transient);Actor->AddInstanceComponent(C);C->SetMobility(EComponentMobility::Movable);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->bUseComplexAsSimpleCollision=true;C->SetVisibility(false);C->RegisterComponent();C->SetWorldLocation(Native(P.origin_m));
            TArray<int32> Indices;Indices.Reserve(P.indices.size());for(auto I:P.indices)Indices.Add(I);
            C->CreateMeshSection(0,Positions(P),Indices,{},{},Colors(Cost->Data->Colors[0].patches[Cost->Next]),{},false);Cost->Components.Add(C);
            if(!C->BeginCollisionCook())return Finish(TEXT("failed"),TEXT("Cook did not start"));
        }
        bool Ready=Cost->Next==int32(Patches.size());
        for(auto C:Cost->Components){if(!C.IsValid()||C->CollisionFailed)return Finish(TEXT("failed"),TEXT("Initial component cook failed"));Ready&=C->CollisionReady;}
        if(!Ready)return Status();Cost->Next=0;Cost->State=TEXT("activating");return Status();
    }
    if(Cost->State==TEXT("activating")){
        for(int32 Count=0;Count<4&&Cost->Next<Cost->Components.Num();++Count,++Cost->Next){auto* C=Cost->Components[Cost->Next].Get();C->SetCollisionResponseToAllChannels(ECR_Block);C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->RecreatePhysicsState();if(!C->BodyInstance.IsValidBodyInstance())return Finish(TEXT("failed"),TEXT("Initial physics body unavailable"));Cost->Creations.Add(C->PhysicsCreations);}
        if(Cost->Next<Cost->Components.Num())return Status();Cost->Next=0;Cost->State=TEXT("refitting");return Status();
    }
    if(Cost->State==TEXT("retire_cooking")){
        const auto& Patches=Cost->Data->Frames.back().patches;
        for(int32 Count=0;Count<4&&Cost->Next<int32(Patches.size())&&UPlanetCollisionComponent::RunningCooks()<4;++Count,++Cost->Next){
            const auto& P=Patches[Cost->Next];auto* Actor=Cost->Actor.Get();auto* C=NewObject<UPlanetCollisionComponent>(Actor,NAME_None,RF_Transient);Actor->AddInstanceComponent(C);C->SetMobility(EComponentMobility::Movable);C->SetCollisionResponseToAllChannels(ECR_Ignore);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->bUseComplexAsSimpleCollision=true;C->SetVisibility(false);C->RegisterComponent();C->SetWorldLocation(Native(P.origin_m));
            TArray<int32> Indices;for(auto I:P.indices)Indices.Add(I);C->CreateMeshSection(0,Positions(P),Indices,{},{},Colors(Cost->Data->Colors.back().patches[Cost->Next]),{},false);Cost->Pending.Add(C);
            const bool Started=C->BeginCollisionCook(Cost->FailCompactCook);Cost->FailCompactCook=false;if(!Started)return RetirementFailure(TEXT("Compact endpoint cook did not start"));
            if(Cost->CancelCompactCook){Cost->Result->SetNumberField(TEXT("jobs_after_retirement_cook_start"),UPlanetCollisionComponent::RunningCooks());return Finish(TEXT("cancelled"),TEXT("Cancelled in the same call as a real compact endpoint cook start"));}
        }
        bool Ready=Cost->Next==int32(Patches.size());for(auto C:Cost->Pending){if(!C.IsValid()||C->CollisionFailed)return RetirementFailure(TEXT("Compact endpoint cook failed"));Ready&=C->CollisionReady;}
        if(!Ready)return Status();Cost->Next=0;Cost->State=TEXT("retire_activating");return Status();
    }
    if(Cost->State==TEXT("retire_activating")){
        for(int32 Count=0;Count<4&&Cost->Next<Cost->Pending.Num();++Count,++Cost->Next){auto* C=Cost->Pending[Cost->Next].Get();if(!C)return RetirementFailure(TEXT("Compact endpoint disappeared"));C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->RecreatePhysicsState();if(!C->BodyInstance.IsValidBodyInstance()||C->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Ignore)return RetirementFailure(TEXT("Compact endpoint staging filter failed"));Cost->PendingCreations.Add(C->PhysicsCreations);}
        if(Cost->Next<Cost->Pending.Num())return Status();Cost->Next=0;Cost->State=TEXT("retire_publish");return Status();
    }
    if(Cost->State==TEXT("retire_publish")){
        const double Started=FPlatformTime::Seconds();bool Valid=Cost->Pending.Num()==int32(Cost->Data->Frames.back().patches.size())&&Cost->PendingCreations.Num()==Cost->Pending.Num();
        for(auto C:Cost->Components)Valid&=C.IsValid()&&C->BodyInstance.IsValidBodyInstance()&&C->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block;
        for(int32 I=0;Valid&&I<Cost->Pending.Num();++I){auto* C=Cost->Pending[I].Get();const auto& P=Cost->Data->Frames.back().patches[I];const auto& Color=Cost->Data->Colors.back().patches[I];
            Valid=C&&C->CollisionReady&&C->BodyInstance.IsValidBodyInstance()&&C->PhysicsCreations==Cost->PendingCreations[I]&&C->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Ignore&&C->GetComponentLocation()==Native(P.origin_m);
            const auto* Section=C?C->GetProcMeshSection(0):nullptr;Valid&=Section&&Section->ProcVertexBuffer.Num()==int32(P.local_cm.size());
            for(int32 V=0;Valid&&V<Section->ProcVertexBuffer.Num();++V){const auto F=P.local_cm[V];const auto B=Color[V];Valid=Section->ProcVertexBuffer[V].Position==FVector(F[0],F[1],F[2])&&Section->ProcVertexBuffer[V].Color==FColor(B[0],B[1],B[2],B[3]);}
        }
        Valid&=RetainedSurfaceQueryable();Cost->Result->SetBoolField(TEXT("old_surface_queryable_during_staging"),Valid);
        if(!Valid)return RetirementFailure(TEXT("Compact endpoint changed or intercepted old surface queries before publication"));
        for(auto C:Cost->Components)C->SetCollisionResponseToAllChannels(ECR_Ignore);for(auto C:Cost->Pending)C->SetCollisionResponseToAllChannels(ECR_Block);
        auto Old=MoveTemp(Cost->Components);Cost->Components=MoveTemp(Cost->Pending);Cost->Creations=MoveTemp(Cost->PendingCreations);
        Cost->Result->SetNumberField(TEXT("retirement_publication_cpu_ms"),(FPlatformTime::Seconds()-Started)*1000);
        const double CleanupStarted=FPlatformTime::Seconds();for(auto C:Old)if(C.IsValid())C->DestroyComponent();Cost->Result->SetNumberField(TEXT("retirement_cleanup_cpu_ms"),(FPlatformTime::Seconds()-CleanupStarted)*1000);
        Cost->Result->SetBoolField(TEXT("compact_endpoint_published"),true);Cost->State=TEXT("refitting");Cost->Next=0;
    }
    if(Cost->State==TEXT("refitting")){
        const auto& Frame=Cost->Data->Frames[Cost->Frame];
        for(int32 Count=0;Count<4&&Cost->Next<Cost->Components.Num();++Count,++Cost->Next){
            auto* C=Cost->Components[Cost->Next].Get();if(!C)return Finish(TEXT("failed"),TEXT("Component disappeared"));
            const double ConversionStart=FPlatformTime::Seconds();auto V=Positions(Frame.patches[Cost->Next]);auto Color=Colors(Cost->Data->Colors[Cost->Frame].patches[Cost->Next]);Cost->ConversionMs+=(FPlatformTime::Seconds()-ConversionStart)*1000;
            const double UpdateStart=FPlatformTime::Seconds();if(!PlanetPreparedCollision::Apply(C,Cost->Data->Shapes[Cost->Frame][Cost->Next],V,Color))return Finish(TEXT("failed"),TEXT("Prepared shape publication failed"));Cost->UpdateMs+=(FPlatformTime::Seconds()-UpdateStart)*1000;
            const auto* Section=C->GetProcMeshSection(0);bool Match=Section&&Section->ProcVertexBuffer.Num()==V.Num()&&C->PhysicsCreations==Cost->Creations[Cost->Next]&&C->GetComponentLocation()==Native(Frame.patches[Cost->Next].origin_m);
            if(Match)for(int32 I=0;I<V.Num();++I){Match&=Section->ProcVertexBuffer[I].Position==V[I]&&Section->ProcVertexBuffer[I].Color==Color[I];++Cost->Data->CheckedColors;}
            if(!Match)return Finish(TEXT("failed"),TEXT("Native float geometry, displayed color or physics creation count changed"));
        }
        if(Cost->Next<Cost->Components.Num())return Status();Cost->Next=0;Cost->State=TEXT("checking");return Status();
    }
    if(Cost->State==TEXT("checking")){
        for(int32 Count=0;Count<4&&Cost->Next<Cost->Components.Num();++Count,++Cost->Next){
            auto* C=Cost->Components[Cost->Next].Get();if(!C)return Finish(TEXT("failed"),TEXT("Component disappeared during query"));const auto& P=Cost->Data->Frames[Cost->Frame].patches[Cost->Next];
            const auto A=P.local_cm[P.indices[0]],B=P.local_cm[P.indices[1]],D=P.local_cm[P.indices[2]];
            const FVector X(A[0],A[1],A[2]),Y(B[0],B[1],B[2]),Z(D[0],D[1],D[2]);
            const FVector Centre=Native(P.origin_m)+(X+Y+Z)/3,Normal=FVector::CrossProduct(Y-X,Z-X).GetSafeNormal(),Start=Centre+Normal*100,End=Centre-Normal*100;
            FHitResult Direct,Scene;FCollisionQueryParams Params(SCENE_QUERY_STAT(PlanetMorphCost),true);Params.bReturnFaceIndex=true;
            const bool Hit=C->LineTraceComponent(Direct,Start,End,Params),WorldHit=C->GetWorld()->LineTraceSingleByChannel(Scene,Start,End,ECC_Visibility,Params);
            auto R=MakeShared<FJsonObject>();R->SetNumberField(TEXT("region"),Cost->Next);R->SetArrayField(TEXT("origin_cm"),Vec(Native(P.origin_m)));R->SetArrayField(TEXT("triangle_local_cm"),{MakeShared<FJsonValueArray>(Vec(X)),MakeShared<FJsonValueArray>(Vec(Y)),MakeShared<FJsonValueArray>(Vec(Z))});R->SetArrayField(TEXT("expected_cm"),Vec(Centre));R->SetArrayField(TEXT("start_cm"),Vec(Start));R->SetArrayField(TEXT("end_cm"),Vec(End));R->SetBoolField(TEXT("component_hit"),Hit);R->SetBoolField(TEXT("world_hit"),WorldHit);R->SetBoolField(TEXT("world_owned"),WorldHit&&Scene.GetComponent()==C);
            const FBox PhysicsBounds=C->BodyInstance.GetBodyBounds();R->SetArrayField(TEXT("physics_bounds_min_cm"),Vec(PhysicsBounds.Min));R->SetArrayField(TEXT("physics_bounds_max_cm"),Vec(PhysicsBounds.Max));
            if(Hit)R->SetArrayField(TEXT("component_cm"),Vec(Direct.ImpactPoint));if(WorldHit)R->SetArrayField(TEXT("world_cm"),Vec(Scene.ImpactPoint));Cost->Traces.Add(MakeShared<FJsonValueObject>(R));
            if(!Hit||!WorldHit||Scene.GetComponent()!=C||FVector::Dist(Direct.ImpactPoint,Centre)>.1||FVector::Dist(Scene.ImpactPoint,Centre)>.1){Cost->Result->SetArrayField(TEXT("failed_frame_traces"),Cost->Traces);return Finish(TEXT("failed"),TEXT("Full-size refit disagrees with actual uploaded triangle"));}
        }
        if(Cost->Next<Cost->Components.Num())return Status();
        auto Sample=MakeShared<FJsonObject>();Sample->SetNumberField(TEXT("alpha"),Cost->Data->Frames[Cost->Frame].alpha);Sample->SetNumberField(TEXT("regions"),Cost->Components.Num());Sample->SetNumberField(TEXT("checked_color_vertices"),double(Cost->Data->CheckedColors));Cost->Data->CheckedColors=0;Sample->SetNumberField(TEXT("maximum_color_channel_error"),Cost->Data->Colors[Cost->Frame].maximum_channel_error);Sample->SetNumberField(TEXT("update_cpu_sum_ms"),Cost->UpdateMs);Sample->SetNumberField(TEXT("conversion_cpu_sum_ms"),Cost->ConversionMs);Sample->SetArrayField(TEXT("traces"),Cost->Traces);Cost->Samples.Add(MakeShared<FJsonValueObject>(Sample));Cost->Traces.Reset();Cost->UpdateMs=0;Cost->ConversionMs=0;Cost->Next=0;
        ++Cost->Frame;if(Cost->Frame==5&&Cost->Data->Retire){Cost->State=TEXT("retire_cooking");return Status();}
        if(Cost->Frame==int32(Cost->Data->Frames.size()))return Finish(TEXT("completed"),TEXT("Batched hidden refits verified; summed CPU cost is not a live frame benchmark"));Cost->State=TEXT("refitting");
    }
    return Status();
}
FString UPlanetScaleTools::CancelScaleMorphCostProbe(){if(!Cost)return TEXT("{\"state\":\"absent\"}");return Finish(TEXT("cancelled"),TEXT("Cancelled owned diagnostic; pending worker and cooks retain slots"));}
void UPlanetScaleTools::DrainMorphCostProbe(){
    if(!Cost)return;CancelScaleMorphCostProbe();if(Cost->Future.IsValid())Cost->Future.Wait();Cost.Reset();
}

FString UPlanetScaleTools::GetScaleMorphCostTracePage(int32 Frame,int32 Offset,int32 Limit){
    if(!Cost||Limit<1||Limit>64||Offset<0||Frame<0||Frame>Cost->Samples.Num())return TEXT("{\"error\":\"Invalid trace page\"}");
    const TArray<TSharedPtr<FJsonValue>>* Values=nullptr;
    if(Frame<Cost->Samples.Num())Values=&Cost->Samples[Frame]->AsObject()->GetArrayField(TEXT("traces"));
    else if(Cost->Result->HasField(TEXT("failed_frame_traces")))Values=&Cost->Result->GetArrayField(TEXT("failed_frame_traces"));
    if(!Values||Offset>Values->Num())return TEXT("{\"error\":\"Trace page unavailable\"}");
    auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("id"),Cost->Result->GetStringField(TEXT("id")));O->SetNumberField(TEXT("frame"),Frame);O->SetNumberField(TEXT("offset"),Offset);O->SetNumberField(TEXT("total"),Values->Num());
    TArray<TSharedPtr<FJsonValue>> Page;for(int32 I=Offset;I<FMath::Min(Offset+Limit,Values->Num());++I)Page.Add((*Values)[I]);O->SetArrayField(TEXT("traces"),Page);return Json(O);
}
