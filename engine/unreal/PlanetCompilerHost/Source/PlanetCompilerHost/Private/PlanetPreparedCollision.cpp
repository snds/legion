#include "PlanetPreparedCollision.h"
#include "PlanetCollisionComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "Physics/PhysicsInterfaceCore.h"

Chaos::FTriangleMeshImplicitObjectPtr PlanetPreparedCollision::Build(const TArray<FVector>& Positions,const TArray<int32>& Indices){
    if(Positions.IsEmpty()||Positions.Num()>100000||Indices.IsEmpty()||Indices.Num()>600000||Indices.Num()%3)return nullptr;
    Chaos::FTriangleMeshImplicitObject::ParticlesType Particles;Particles.AddParticles(Positions.Num());
    for(int32 I=0;I<Positions.Num();++I){if(Positions[I].ContainsNaN())return nullptr;Particles.SetX(I,Chaos::FVec3f(Positions[I]));}
    TArray<Chaos::TVec3<int32>> Triangles;Triangles.Reserve(Indices.Num()/3);
    for(int32 I=0;I<Indices.Num();I+=3){for(int32 K=0;K<3;++K)if(!Positions.IsValidIndex(Indices[I+K]))return nullptr;
        // Match the procedural-mesh cook's flipped normal convention.
        Triangles.Emplace(Indices[I+2],Indices[I+1],Indices[I]);}
    TArray<uint16> Materials;Materials.Init(0,Triangles.Num());
    return Chaos::FTriangleMeshImplicitObjectPtr(new Chaos::FTriangleMeshImplicitObject(MoveTemp(Particles),MoveTemp(Triangles),MoveTemp(Materials)));
}
bool PlanetPreparedCollision::Apply(UPlanetCollisionComponent* C,Chaos::FTriangleMeshImplicitObjectPtr Mesh,const TArray<FVector>& Positions,const TArray<FColor>& Colors){
    check(IsInGameThread());
    if(!C||!Mesh||!C->CollisionReady||!C->BodyInstance.IsValidBodyInstance()||C->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly||C->GetComponentScale()!=FVector::OneVector||!C->GetComponentQuat().Equals(FQuat::Identity,0))return false;
    auto* Section=C->GetProcMeshSection(0);auto* Setup=C->GetBodySetup();
    if(!Section||!Setup||(!Colors.IsEmpty()&&Colors.Num()!=Positions.Num())||Positions.Num()!=Section->ProcVertexBuffer.Num()||Mesh->Elements().GetNumTriangles()!=Section->ProcIndexBuffer.Num()/3)return false;
    bool Applied=false;
    FPhysicsCommand::ExecuteWrite(C->BodyInstance.GetPhysicsActor(),[&](FPhysicsActorHandle Actor){
        TArray<FPhysicsShapeHandle> Shapes;C->BodyInstance.GetAllShapes_AssumesLocked(Shapes);
        if(Shapes.Num()!=1||FPhysicsInterface::GetShapeType(Shapes[0])!=ECollisionShapeType::Trimesh)return;
        Chaos::FImplicitObjectPtr Geometry(Mesh.GetReference());FPhysicsInterface::SetGeometry(Shapes[0],MoveTemp(Geometry));Applied=true;
    });
    if(!Applied)return false;
    Setup->TriMeshGeometries.Reset();Setup->TriMeshGeometries.Add(Mesh);
    // Avoid the stock vertex refit: it leaves the outer mesh bounds stale.
    const bool Collision=Section->bEnableCollision;Section->bEnableCollision=false;
    C->UpdateMeshSection(0,Positions,{},{},Colors,{});Section->bEnableCollision=Collision;
    return true;
}
