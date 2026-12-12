#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "PlanetCollisionComponent.generated.h"

// Editor-world cooking explicitly bypasses PMC's synchronous editor fallback.
UCLASS(Transient)
class UPlanetCollisionComponent final : public UProceduralMeshComponent {
    GENERATED_BODY()
public:
    bool BeginCollisionCook(bool InjectFailure=false);
    void CancelCollisionCook(){Cancelled=true;CollisionReady=false;}
    bool CollisionReady=false;
    bool CollisionFailed=false;
    int32 PhysicsCreations=0,CookedTriangles=0;
    virtual void OnCreatePhysicsState() override;
    double CookWallMs=0,StartCPUms=0;
    static int32 RunningCooks();
    static int32 PeakCooks();
    static int32 DiscardedCooks();
    static void DrainCooks();
    virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
private:
    bool Cancelled=false,Cooking=false;
};
