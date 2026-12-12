#include "PlanetDiagnosticTerrain.h"
#include "PlanetTerrainTools.h"
#include "PlanetTerrainData.h"
#include "ProceduralMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Editor.h"
#include "LevelEditorViewport.h"
#include "HAL/PlatformTime.h"
#include "Dom/JsonObject.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace
{
TArray<TSharedPtr<FJsonValue>> Vals(std::initializer_list<double> V){TArray<TSharedPtr<FJsonValue>> A;for(double D:V)A.Add(MakeShared<FJsonValueNumber>(D));return A;}
TArray<TSharedPtr<FJsonValue>> Vec(const FVector& V){return Vals({V.X,V.Y,V.Z});}
TSharedRef<FJsonObject> TransformJson(const FTransform& T){auto O=MakeShared<FJsonObject>();const auto Q=T.GetRotation();O->SetArrayField(TEXT("location_cm"),Vec(T.GetLocation()));O->SetArrayField(TEXT("rotation_quat_xyzw"),Vals({Q.X,Q.Y,Q.Z,Q.W}));O->SetArrayField(TEXT("scale_xyz"),Vec(T.GetScale3D()));return O;}
FString ModeName(EPlanetTerrainMode M){return M==EPlanetTerrainMode::Detail?TEXT("detail"):M==EPlanetTerrainMode::Error?TEXT("error"):TEXT("elevation");}
FVector ToSource(const FVector& V){return FVector(V.X/100,-V.Y/100,V.Z/100);}
}

void UPlanetTerrainCook::Start(TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> InData,APlanetDiagnosticTerrain* InActor,uint64 InGeneration)
{
    check(IsInGameThread());Data=MoveTemp(InData);Actor=InActor;Generation=InGeneration;RevisionId=Data->RevisionId;
    Setup=NewObject<UBodySetup>(this,NAME_None,RF_Transient);Setup->BodySetupGuid=FGuid::NewGuid();Setup->bGenerateMirroredCollision=false;
    Setup->bDoubleSidedGeometry=true;Setup->CollisionTraceFlag=CTF_UseComplexAsSimple;Setup->bSupportUVsAndFaceRemap=true;Setup->bSupportFaceRemapOnMeshBVH=true;
    Started=FPlatformTime::Seconds();
    Setup->CreatePhysicsMeshesAsync(FOnAsyncPhysicsCookFinished::CreateUObject(this,&UPlanetTerrainCook::Finished));
    SnapshotMilliseconds=(FPlatformTime::Seconds()-Started)*1000;
}
bool UPlanetTerrainCook::GetPhysicsTriMeshData(FTriMeshCollisionData* Out,bool)
{
    if(!Data||!Out)return false;Out->Vertices.Reserve(Data->Vertices.Num());for(const FVector& V:Data->Vertices)Out->Vertices.Add(FVector3f(V));
    Out->Indices.Reserve(Data->Triangles.Num()/3);for(int32 I=0;I<Data->Triangles.Num();I+=3){FTriIndices T;T.v0=Data->Triangles[I];T.v1=Data->Triangles[I+1];T.v2=Data->Triangles[I+2];Out->Indices.Add(T);Out->MaterialIndices.Add(0);}
    Out->bFlipNormals=true;Out->bDeformableMesh=false;Out->bFastCook=true;return true;
}
bool UPlanetTerrainCook::ContainsPhysicsTriMeshData(bool) const {return Data&&Data->Triangles.Num()>=3;}
bool UPlanetTerrainCook::GetTriMeshSizeEstimates(FTriMeshCollisionDataEstimates& Out,bool) const {Out.VerticeCount=Data?Data->Vertices.Num():0;return true;}
void UPlanetTerrainCook::Finished(bool bSuccess)
{
    check(IsInGameThread());CookMilliseconds=(FPlatformTime::Seconds()-Started)*1000;
    int32 Count=0;if(Setup)for(const auto& Mesh:Setup->TriMeshGeometries)if(Mesh)Count+=Mesh->Elements().GetNumTriangles();
    bValidGeometry=bSuccess&&Setup&&Setup->bCreatedPhysicsMeshes&&Count==Data->Triangles.Num()/3&&Count>0;bComplete=true;
    if(Actor.IsValid())Actor->PublishCook(this,Generation);
}

UPlanetTerrainCollision::UPlanetTerrainCollision()
{
    SetFlags(RF_Transient);SetMobility(EComponentMobility::Movable);SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCollisionResponseToAllChannels(ECR_Block);SetGenerateOverlapEvents(false);SetCanEverAffectNavigation(false);PrimaryComponentTick.bCanEverTick=false;
}
UBodySetup* UPlanetTerrainCollision::GetBodySetup()
{
    if(ActiveCook&&ActiveCook->bValidGeometry)return ActiveCook->Setup;
    if(!EmptySetup){EmptySetup=NewObject<UBodySetup>(this,NAME_None,RF_Transient);EmptySetup->bNeverNeedsCookedCollisionData=true;}
    return EmptySetup;
}
FBoxSphereBounds UPlanetTerrainCollision::CalcBounds(const FTransform& T) const
{FBox B(ForceInit);if(ActiveCook&&ActiveCook->Data)for(const FVector& V:ActiveCook->Data->Vertices)B+=V;if(!B.IsValid)B=FBox(FVector(-1),FVector(1));return FBoxSphereBounds(B).TransformBy(T);}
bool UPlanetTerrainCollision::Adopt(UPlanetTerrainCook* Record)
{
    check(IsInGameThread());check(Record&&Record->bValidGeometry&&Record->IsComplete());auto* Previous=ActiveCook.Get();
    ActiveCook=Record;SetCollisionEnabled(ECollisionEnabled::QueryOnly);RecreatePhysicsState();UpdateBounds();
    if(IsPhysicsStateCreated()&&GetBodyInstance()&&GetBodyInstance()->IsValidBodyInstance())return true;
    ActiveCook=Previous;SetCollisionEnabled(Previous?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);RecreatePhysicsState();UpdateBounds();return false;
}

APlanetDiagnosticTerrain::APlanetDiagnosticTerrain()
{
    bIsEditorOnlyActor=true;PrimaryActorTick.bCanEverTick=false;
    Ground=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TerrainSurface"));SetRootComponent(Ground);Ground->SetFlags(RF_Transient);Ground->SetMobility(EComponentMobility::Movable);
    Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);Ground->SetGenerateOverlapEvents(false);Ground->SetCanEverAffectNavigation(false);Ground->SetCastShadow(false);Ground->bUseEditorCompositing=false;
    Collision=CreateDefaultSubobject<UPlanetTerrainCollision>(TEXT("SharedTerrainCollision"));Collision->SetupAttachment(Ground);
}
bool APlanetDiagnosticTerrain::Initialize(const FString& Id,bool DirtyBefore,FString& Error)
{
    if(!GEngine||!GEngine->VertexColorViewModeMaterial_ColorOnly||!GEngine->VertexColorViewModeMaterial_ColorOnly->GetShadingModels().HasShadingModel(MSM_Unlit)||GEngine->VertexColorViewModeMaterial_ColorOnly->GetBlendMode()!=BLEND_Opaque)
    {Error=TEXT("The preloaded opaque unlit diagnostic material is unavailable.");return false;}
    Ground->SetMaterial(0,GEngine->VertexColorViewModeMaterial_ColorOnly);DisplayId=Id;bDirtyBefore=DirtyBefore;
    SetActorLabel(TEXT("PlanetCompiler — shared terrain hierarchy (transient)"),false);return true;
}
uint64 APlanetDiagnosticTerrain::BeginRequest(const FString& JobId,EPlanetTerrainMode InMode)
{check(IsInGameThread());PendingJobId=JobId;PendingMode=InMode;bPending=true;LastPublicationError.Reset();return ++RequestGeneration;}
void APlanetDiagnosticTerrain::CancelPending(){++RequestGeneration;bPending=false;PendingJobId.Reset();}
bool APlanetDiagnosticTerrain::SupportedTransform() const
{
    // An unattached root component stores the actor's world translation in its
    // relative transform. Only the collision child's relative transform is identity.
    // Relative identity alone is insufficient: absolute child flags bypass the
    // parent, and Unreal's default transform tolerance permits metre-scale drift.
    const FTransform GroundWorld=Ground->GetComponentTransform(),CollisionWorld=Collision->GetComponentTransform();
    return GetRootComponent()==Ground&&Ground->GetAttachParent()==nullptr&&Collision->GetAttachParent()==Ground
        &&GetActorTransform().GetScale3D().Equals(FVector::OneVector,1e-12)&&GetActorQuat().Equals(FQuat::Identity,1e-12)
        &&GetActorLocation().Equals(FVector(0,0,10000000),1e-8)
        &&!Collision->IsUsingAbsoluteLocation()&&!Collision->IsUsingAbsoluteRotation()&&!Collision->IsUsingAbsoluteScale()
        &&Collision->GetRelativeTransform().Equals(FTransform::Identity,1e-12)
        &&CollisionWorld.GetTranslation().Equals(GroundWorld.GetTranslation(),1e-8)
        &&CollisionWorld.GetRotation().Equals(GroundWorld.GetRotation(),1e-12)
        &&CollisionWorld.GetScale3D().Equals(GroundWorld.GetScale3D(),1e-12);
}
bool APlanetDiagnosticTerrain::HasActive() const{return Active.IsValid();}
void APlanetDiagnosticTerrain::PublishCook(UPlanetTerrainCook* Cook,uint64 Generation)
{
    check(IsInGameThread());if(Generation!=RequestGeneration||!bPending||Cook->IsCancelled())return;
    bPending=false;
    if(!Cook->bValidGeometry){LastPublicationError=TEXT("Cook did not return all expected valid collision triangles; previous revision retained.");return;}
    if(!SupportedTransform()){LastPublicationError=TEXT("Terrain transform differs from the declared inspection placement; previous revision retained.");return;}
    if(!GetWorld()||GetWorld()->WorldType!=EWorldType::Editor||!GEditor||GEditor->PlayWorld)
    {LastPublicationError=TEXT("Editor world is unavailable or PIE is active; previous revision retained.");return;}
    const double Started=FPlatformTime::Seconds();const auto& D=*Cook->Data;const TArray<FVector2D> UV;const TArray<FProcMeshTangent> Tangents;
    if(!Collision->Adopt(Cook)){LastPublicationError=TEXT("Engine collision registration failed; previous revision retained.");return;}
    Ground->CreateMeshSection_LinearColor(0,D.Vertices,D.Triangles,D.Normals,UV,D.Colors[uint8(PendingMode)],Tangents,false,false);
    Active=Cook->Data;ActiveJobId=PendingJobId;RevisionId=D.RevisionId;CollisionRevisionId=Collision->ActiveCook->RevisionId;Mode=AppliedMode=PendingMode;++PublicationCount;
    LastPublishedSeconds=FPlatformTime::Seconds();LastApplyMilliseconds=(LastPublishedSeconds-Started)*1000;if(GEditor)GEditor->RedrawLevelEditingViewports(false);
}
bool APlanetDiagnosticTerrain::ChangeMode(EPlanetTerrainMode InMode,FString& Error)
{
    if(!Active||uint8(InMode)>2||!SupportedTransform()){Error=TEXT("An active terrain with its declared transform is required.");return false;}
    const TArray<FVector2D> UV;const TArray<FProcMeshTangent> Tangents;
    Ground->UpdateMeshSection_LinearColor(0,Active->Vertices,Active->Normals,UV,Active->Colors[uint8(InMode)],Tangents,false);Mode=AppliedMode=InMode; if(bPending)PendingMode=InMode;
    if(GEditor)GEditor->RedrawLevelEditingViewports(false);return true;
}
void APlanetDiagnosticTerrain::Destroyed(){CancelPending();Super::Destroyed();}
void APlanetDiagnosticTerrain::PostEditChangeProperty(FPropertyChangedEvent& Event)
{Super::PostEditChangeProperty(Event);FString Error;if(!ChangeMode(Mode,Error))Mode=AppliedMode;}
void APlanetDiagnosticTerrain::FocusTerrain()
{
    if(Active&&SupportedTransform()&&GEditor&&!GEditor->PlayWorld&&GCurrentLevelEditingViewportClient&&GEditor->GetLevelViewportClients().Contains(GCurrentLevelEditingViewportClient))
    {auto* V=GCurrentLevelEditingViewportClient;V->ToggleOrbitCamera(false);V->SetViewRotation(FRotator(-35,-45,0));V->FocusViewportOnBox(Ground->Bounds.GetBox(),true);GEditor->RedrawLevelEditingViewports(false);}
}

TSharedRef<FJsonObject> APlanetDiagnosticTerrain::Status() const
{
    auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetBoolField(TEXT("visible"),HasActive());O->SetBoolField(TEXT("pending"),bPending);O->SetStringField(TEXT("display_id"),DisplayId);O->SetStringField(TEXT("job_id"),ActiveJobId);O->SetStringField(TEXT("pending_job_id"),PendingJobId);
    O->SetStringField(TEXT("revision_id"),RevisionId);O->SetStringField(TEXT("collision_revision_id"),Collision->ActiveCook?Collision->ActiveCook->RevisionId:TEXT(""));O->SetStringField(TEXT("collision_source_id"),Collision->ActiveCook&&Collision->ActiveCook->Data?Collision->ActiveCook->Data->SourceId:TEXT(""));O->SetStringField(TEXT("actor_ref_path"),GetPathName());O->SetStringField(TEXT("mode"),ModeName(AppliedMode));
    O->SetBoolField(TEXT("world_dirty_before"),bDirtyBefore);O->SetBoolField(TEXT("world_package_dirty"),GetWorld()&&GetWorld()->GetOutermost()->IsDirty());O->SetBoolField(TEXT("supported_transform"),SupportedTransform());O->SetObjectField(TEXT("inspection_transform"),TransformJson(Ground->GetComponentTransform()));
    O->SetBoolField(TEXT("collision_enabled"),Collision->GetCollisionEnabled()==ECollisionEnabled::QueryOnly&&Collision->IsPhysicsStateCreated()&&Collision->BodyInstance.IsValidBodyInstance());O->SetBoolField(TEXT("render_collision_enabled"),Ground->GetCollisionEnabled()!=ECollisionEnabled::NoCollision);
    O->SetNumberField(TEXT("publication_count"),PublicationCount);O->SetNumberField(TEXT("last_apply_ms"),LastApplyMilliseconds);O->SetStringField(TEXT("publication_error"),LastPublicationError);O->SetStringField(TEXT("scope"),Scope);
    if(Active)
    {
        O->SetStringField(TEXT("source_id"),Active->SourceId);O->SetStringField(TEXT("region_job_id"),Active->Request.RegionJobId);O->SetStringField(TEXT("region_recipe_id"),Active->Request.Region->RecipeId);O->SetNumberField(TEXT("snapshot_index"),Active->Request.Snapshot);O->SetNumberField(TEXT("time_years"),Active->Request.Region->Snapshots[Active->Request.Snapshot].Years);
        O->SetStringField(TEXT("selection"),Active->Request.Selection);O->SetNumberField(TEXT("max_error_m"),Active->MaxErrorM);O->SetNumberField(TEXT("error_margin_m"),Active->ErrorMarginM);O->SetNumberField(TEXT("leaf_count"),Active->Leaves.Num());O->SetNumberField(TEXT("prepare_ms"),Active->PrepareMilliseconds);
        const auto* Section=Ground->GetProcMeshSection(0);O->SetNumberField(TEXT("vertex_count"),Section?Section->ProcVertexBuffer.Num():0);O->SetNumberField(TEXT("triangle_count"),Section?Section->ProcIndexBuffer.Num()/3:0);
        if(Collision->ActiveCook){O->SetNumberField(TEXT("cook_ms"),Collision->ActiveCook->CookMilliseconds);O->SetNumberField(TEXT("cook_snapshot_ms"),Collision->ActiveCook->SnapshotMilliseconds);O->SetStringField(TEXT("collision_body_guid"),Collision->ActiveCook->Setup->BodySetupGuid.ToString());}
    }
    return O;
}

TSharedPtr<FJsonObject> APlanetDiagnosticTerrain::Query(double X,double Y,FString& Error) const
{
    if(!Active||!SupportedTransform()||!FMath::IsFinite(X)||!FMath::IsFinite(Y)||FMath::Abs(X)>Active->Request.Region->Request.WidthM*.5||FMath::Abs(Y)>Active->Request.Region->Request.WidthM*.5)
    {Error=TEXT("Query requires an active supported transform and finite coordinates inside the source square.");return nullptr;}
    const auto* S=Ground->GetProcMeshSection(0);if(!S){Error=TEXT("Actual uploaded terrain section is missing.");return nullptr;}
    for(int32 I=0;I<S->ProcIndexBuffer.Num();I+=3)
    {
        const FVector A0=ToSource(S->ProcVertexBuffer[S->ProcIndexBuffer[I]].Position),B=ToSource(S->ProcVertexBuffer[S->ProcIndexBuffer[I+1]].Position),C=ToSource(S->ProcVertexBuffer[S->ProcIndexBuffer[I+2]].Position);
        const double Den=(B.Y-C.Y)*(A0.X-C.X)+(C.X-B.X)*(A0.Y-C.Y);if(FMath::Abs(Den)<1e-20)continue;
        const double U=((B.Y-C.Y)*(X-C.X)+(C.X-B.X)*(Y-C.Y))/Den,V=((C.Y-A0.Y)*(X-C.X)+(A0.X-C.X)*(Y-C.Y))/Den,W=1-U-V;
        if(U< -1e-10||V< -1e-10||W< -1e-10)continue;
        const FVector P=A0*U+B*V+C*W,N=FVector::CrossProduct(B-A0,C-A0).GetSafeNormal();FVector Ref,RefNormal;int32 RefTriangle;
        if(!TerrainSourceQuery(Active->Request,X,Y,Ref,RefNormal,RefTriangle)){Error=TEXT("Source query reconstruction failed.");return nullptr;}
        auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("revision_id"),RevisionId);O->SetStringField(TEXT("source_id"),Active->SourceId);O->SetStringField(TEXT("collision_revision_id"),Collision->ActiveCook?Collision->ActiveCook->RevisionId:TEXT(""));
        O->SetObjectField(TEXT("inspection_transform"),TransformJson(Ground->GetComponentTransform()));O->SetNumberField(TEXT("triangle_index"),I/3);O->SetStringField(TEXT("leaf_key"),Active->Leaves[Active->TriangleLeaves[I/3]].Key);O->SetArrayField(TEXT("node_ids"),Vals({double(Active->NodeIds[S->ProcIndexBuffer[I]]),double(Active->NodeIds[S->ProcIndexBuffer[I+1]]),double(Active->NodeIds[S->ProcIndexBuffer[I+2]])}));
        O->SetArrayField(TEXT("barycentric"),Vals({U,V,W}));O->SetArrayField(TEXT("source_local_m"),Vec(P));O->SetArrayField(TEXT("normal_local"),Vec(N));O->SetArrayField(TEXT("world_cm"),Vec(Ground->GetComponentTransform().TransformPosition(FVector(P.X*100,-P.Y*100,P.Z*100))));
        O->SetNumberField(TEXT("source_reference_height_m"),Ref.Z);O->SetNumberField(TEXT("source_reference_triangle_index"),RefTriangle);O->SetNumberField(TEXT("source_error_m"),FMath::Abs(P.Z-Ref.Z));return O;
    }
    Error=TEXT("No actual uploaded triangle contains this query.");return nullptr;
}
TSharedPtr<FJsonObject> APlanetDiagnosticTerrain::Trace(double X,double Y,FString& Error) const
{
    if(!Active||!SupportedTransform()||!FMath::IsFinite(X)||!FMath::IsFinite(Y)||FMath::Abs(X)>Active->Request.Region->Request.WidthM*.5||FMath::Abs(Y)>Active->Request.Region->Request.WidthM*.5)
    {Error=TEXT("Trace requires an active supported transform and finite coordinates inside the source square.");return nullptr;}
    if(!Collision->ActiveCook||!Collision->ActiveCook->Data||Collision->ActiveCook->RevisionId!=RevisionId||Collision->ActiveCook->Data->SourceId!=Active->SourceId)
    {Error=TEXT("Collision identity differs from the displayed revision; refusing a stale trace.");return nullptr;}
    const double Started=FPlatformTime::Seconds();const FTransform T=Collision->GetComponentTransform();const FVector Start=T.TransformPosition(FVector(X*100,-Y*100,(Active->MaximumM+100)*100)),End=T.TransformPosition(FVector(X*100,-Y*100,(Active->MinimumM-100)*100));
    FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(PlanetTerrainProbe),true);Params.bReturnFaceIndex=true;const bool bHit=Collision->LineTraceComponent(Hit,Start,End,Params);
    auto O=MakeShared<FJsonObject>();O->SetBoolField(TEXT("ok"),true);O->SetBoolField(TEXT("hit"),bHit);
    O->SetStringField(TEXT("revision_id"),RevisionId);O->SetStringField(TEXT("source_id"),Collision->ActiveCook->Data->SourceId);O->SetStringField(TEXT("collision_revision_id"),Collision->ActiveCook->RevisionId);O->SetObjectField(TEXT("inspection_transform"),TransformJson(T));
    O->SetNumberField(TEXT("elapsed_ms"),(FPlatformTime::Seconds()-Started)*1000);O->SetNumberField(TEXT("face_index"),bHit?Hit.FaceIndex:INDEX_NONE);
    if(bHit){O->SetArrayField(TEXT("world_cm"),Vec(Hit.ImpactPoint));O->SetArrayField(TEXT("source_local_m"),Vec(ToSource(T.InverseTransformPosition(Hit.ImpactPoint))));O->SetArrayField(TEXT("normal_world"),Vec(Hit.ImpactNormal));}return O;
}
TSharedPtr<FJsonObject> APlanetDiagnosticTerrain::MeshDocument(FString& Error) const
{
    if(!Active||!SupportedTransform()){Error=TEXT("An active supported terrain is required.");return nullptr;}const auto* S=Ground->GetProcMeshSection(0);if(!S){Error=TEXT("Actual uploaded mesh is missing.");return nullptr;}
    auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("revision_id"),RevisionId);O->SetStringField(TEXT("collision_revision_id"),Collision->ActiveCook?Collision->ActiveCook->RevisionId:TEXT(""));O->SetStringField(TEXT("source_id"),Active->SourceId);O->SetObjectField(TEXT("inspection_transform"),TransformJson(Ground->GetComponentTransform()));
    TArray<TSharedPtr<FJsonValue>> Vertices,Triangles,NodeIds,TileIds;
    for(const auto& V:S->ProcVertexBuffer)Vertices.Add(MakeShared<FJsonValueArray>(Vec(V.Position)));
    for(int32 I=0;I<S->ProcIndexBuffer.Num();I+=3)Triangles.Add(MakeShared<FJsonValueArray>(Vals({double(S->ProcIndexBuffer[I]),double(S->ProcIndexBuffer[I+1]),double(S->ProcIndexBuffer[I+2])})));
    for(int32 V:Active->NodeIds)NodeIds.Add(MakeShared<FJsonValueNumber>(V));for(int32 V:Active->TriangleLeaves)TileIds.Add(MakeShared<FJsonValueNumber>(V));
    O->SetArrayField(TEXT("vertices_cm"),Vertices);O->SetArrayField(TEXT("triangles"),Triangles);O->SetArrayField(TEXT("node_ids"),NodeIds);O->SetArrayField(TEXT("triangle_tiles"),TileIds);return O;
}

void APlanetDiagnosticTerrain::StartFollowing()
{
    const FString Result=UPlanetTerrainTools::StartTerrainTracking(DisplayId);
    if(Result.Contains(TEXT("\"ok\":false")))FollowingState=Result;
}
void APlanetDiagnosticTerrain::StopFollowing()
{
    if(!TrackingId.IsEmpty())UPlanetTerrainTools::StopTerrainTracking(TrackingId);
}
