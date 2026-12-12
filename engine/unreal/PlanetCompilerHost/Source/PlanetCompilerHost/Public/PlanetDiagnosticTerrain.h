#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/PrimitiveComponent.h"
#include "Interfaces/Interface_CollisionDataProvider.h"
#include "PlanetDiagnosticTerrain.generated.h"

class UBodySetup;
class UProceduralMeshComponent;
class FJsonObject;
struct FTerrainData;
class APlanetDiagnosticTerrain;

/** An actor-independent owner keeps the input and body alive through world cleanup. */
UCLASS(Transient)
class UPlanetTerrainCook final : public UObject, public IInterface_CollisionDataProvider
{
    GENERATED_BODY()
public:
    void Start(TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> InData,APlanetDiagnosticTerrain* InActor,uint64 InGeneration);
    void Cancel() { bCancelled=true; }
    bool IsComplete() const { return bComplete; }
    bool IsCancelled() const { return bCancelled; }
    virtual bool GetPhysicsTriMeshData(FTriMeshCollisionData* Out,bool) override;
    virtual bool ContainsPhysicsTriMeshData(bool) const override;
    virtual bool GetTriMeshSizeEstimates(FTriMeshCollisionDataEstimates& Out,bool) const override;
    virtual bool WantsNegXTriMesh() override { return false; }
    UPROPERTY(Transient) TObjectPtr<UBodySetup> Setup;
    TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Data;
    FString RevisionId;
    double CookMilliseconds=0, SnapshotMilliseconds=0;
    bool bValidGeometry=false;
private:
    void Finished(bool bSuccess);
    TWeakObjectPtr<APlanetDiagnosticTerrain> Actor;
    uint64 Generation=0;
    double Started=0;
    bool bComplete=false,bCancelled=false;
};

UCLASS(Transient)
class UPlanetTerrainCollision final : public UPrimitiveComponent
{
    GENERATED_BODY()
public:
    UPlanetTerrainCollision();
    virtual UBodySetup* GetBodySetup() override;
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override { return nullptr; }
    bool Adopt(UPlanetTerrainCook* Record);
    UPROPERTY(Transient) TObjectPtr<UPlanetTerrainCook> ActiveCook;
private:
    UPROPERTY(Transient) TObjectPtr<UBodySetup> EmptySetup;
};

UENUM()
enum class EPlanetTerrainMode : uint8 { Elevation, Detail, Error };

UCLASS(Transient,NotPlaceable,HideCategories=(Collision,Physics,Networking,Replication,Cooking,Input,HLOD))
class APlanetDiagnosticTerrain final : public AActor
{
    GENERATED_BODY()
public:
    APlanetDiagnosticTerrain();
    bool Initialize(const FString& InDisplayId,bool DirtyBefore,FString& Error);
    uint64 BeginRequest(const FString& JobId,EPlanetTerrainMode InMode);
    void PublishCook(UPlanetTerrainCook* Cook,uint64 Generation);
    void CancelPending();
    bool ChangeMode(EPlanetTerrainMode InMode,FString& Error);
    bool SupportedTransform() const;
    bool HasActive() const;
    TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> ActiveData() const { return Active; }
    bool IsPending() const { return bPending; }
    int32 Publications() const { return PublicationCount; }
    double ApplyMilliseconds() const { return LastApplyMilliseconds; }
    double PublicationSeconds() const { return LastPublishedSeconds; }
    UFUNCTION(CallInEditor,Category="Terrain|Following") void StartFollowing();
    UFUNCTION(CallInEditor,Category="Terrain|Following") void StopFollowing();
    UPROPERTY(VisibleAnywhere,Transient,Category="Terrain|Following") FString TrackingId;
    UPROPERTY(VisibleAnywhere,Transient,Category="Terrain|Following") FString FollowingState=TEXT("stopped");
    virtual void Destroyed() override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
    UFUNCTION(CallInEditor,Category="Terrain|Controls") void FocusTerrain();
    UPROPERTY(EditAnywhere,Transient,Category="Terrain|Controls") EPlanetTerrainMode Mode=EPlanetTerrainMode::Elevation;
    UPROPERTY(VisibleAnywhere,Transient,Category="Terrain|Recorded state") FString DisplayId;
    UPROPERTY(VisibleAnywhere,Transient,Category="Terrain|Recorded state") FString RevisionId;
    UPROPERTY(VisibleAnywhere,Transient,Category="Terrain|Recorded state") FString CollisionRevisionId;
    UPROPERTY(VisibleAnywhere,Transient,Category="Terrain|Diagnostic limits") FString Scope=TEXT("Bounded source approximation; no new physical detail. Discrete LOD changes, no streaming or production walkable world.");
    TSharedRef<FJsonObject> Status() const;
    TSharedPtr<FJsonObject> Query(double EastM,double NorthM,FString& Error) const;
    TSharedPtr<FJsonObject> Trace(double EastM,double NorthM,FString& Error) const;
    TSharedPtr<FJsonObject> MeshDocument(FString& Error) const;
    FString LastPublicationError;
private:
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Ground;
    UPROPERTY(Transient) TObjectPtr<UPlanetTerrainCollision> Collision;
    TSharedPtr<const FTerrainData,ESPMode::ThreadSafe> Active;
    FString ActiveJobId,PendingJobId;
    EPlanetTerrainMode PendingMode=EPlanetTerrainMode::Elevation,AppliedMode=EPlanetTerrainMode::Elevation;
    uint64 RequestGeneration=0;
    bool bDirtyBefore=false,bPending=false;
    double LastApplyMilliseconds=0,LastPublishedSeconds=0;
    int32 PublicationCount=0;
};
