#include "PlanetCollisionComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Async/TaskGraphInterfaces.h"
#include "HAL/PlatformProcess.h"
namespace { int32 Running=0,Peak=0,Discarded=0; }
int32 UPlanetCollisionComponent::RunningCooks(){check(IsInGameThread());return Running;}
int32 UPlanetCollisionComponent::PeakCooks(){check(IsInGameThread());return Peak;}
void UPlanetCollisionComponent::DrainCooks(){
    check(IsInGameThread());
    // Shutdown only: no module callback may outlive its code. Normal globe stop
    // stays nonblocking; its cancelled jobs retain their bounded slots.
    while(Running>0&&FTaskGraphInterface::IsRunning()){
        FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
        FPlatformProcess::SleepNoStats(0.001f);
    }
}
int32 UPlanetCollisionComponent::DiscardedCooks(){check(IsInGameThread());return Discarded;}
bool UPlanetCollisionComponent::BeginCollisionCook(bool InjectFailure){
    check(IsInGameThread());
    if(Running>=4||Cooking||Cancelled||CollisionReady||CollisionFailed)return false;
    auto* Section=GetProcMeshSection(0);
    if(!Section||Section->ProcVertexBuffer.IsEmpty()||Section->ProcVertexBuffer.Num()>100000||Section->ProcIndexBuffer.IsEmpty()||Section->ProcIndexBuffer.Num()>600000){CollisionFailed=true;return false;}
    const double Started=FPlatformTime::Seconds();
    const int32 ExpectedTriangles=Section->ProcIndexBuffer.Num()/3;
    Section->bEnableCollision=true;
    auto* Body=NewObject<UBodySetup>(this,NAME_None,RF_Transient);
    Body->BodySetupGuid=FGuid::NewGuid();Body->bGenerateMirroredCollision=false;
    Body->bDoubleSidedGeometry=true;Body->CollisionTraceFlag=CTF_UseComplexAsSimple;
    // A cancelled owner must not GC the body before the engine's finish task.
    // Do not abort the engine helper: it suppresses the completion callback.
    // Logical cancellation leaves the bounded slot occupied until it finishes.
    Cooking=true;Body->AddToRoot();++Running;Peak=FMath::Max(Peak,Running);
    const TWeakObjectPtr<UPlanetCollisionComponent> Owner(this);
    Body->CreatePhysicsMeshesAsync(FOnAsyncPhysicsCookFinished::CreateLambda([Owner,Body,Started,InjectFailure,ExpectedTriangles](bool Success){
        check(IsInGameThread());--Running;
        if(Owner.IsValid()&&!Owner->Cancelled){
            Owner->Cooking=false;Owner->CookWallMs=(FPlatformTime::Seconds()-Started)*1000;
            int32 Triangles=0;for(const auto& Mesh:Body->TriMeshGeometries)if(Mesh)Triangles+=Mesh->Elements().GetNumTriangles();
            Owner->CookedTriangles=Triangles;
            Success=Success&&!InjectFailure&&Triangles==ExpectedTriangles;
            Owner->CollisionReady=Success;Owner->CollisionFailed=!Success;
            if(Success)Owner->ProcMeshBodySetup=Body;
        }
        if(!Owner.IsValid()||Owner->Cancelled)++Discarded;
        Body->RemoveFromRoot();
    }));
    StartCPUms=(FPlatformTime::Seconds()-Started)*1000;return true;
}
void UPlanetCollisionComponent::OnComponentDestroyed(bool Hierarchy){
    CancelCollisionCook();
    Super::OnComponentDestroyed(Hierarchy);
}

void UPlanetCollisionComponent::OnCreatePhysicsState(){Super::OnCreatePhysicsState();++PhysicsCreations;}
