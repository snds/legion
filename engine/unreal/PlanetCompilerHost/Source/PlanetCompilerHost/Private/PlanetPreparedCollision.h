#pragma once
#include "CoreMinimal.h"
#include "Chaos/TriangleMeshImplicitObject.h"
class UPlanetCollisionComponent;
namespace PlanetPreparedCollision {
// Worker-only geometry construction. Arrays are the actual uploaded centimetres.
Chaos::FTriangleMeshImplicitObjectPtr Build(const TArray<FVector>& Positions,const TArray<int32>& Indices);
// Game-thread publication into one existing identity-transform query-only body.
// The prepared mesh is immutable after publication; render positions must match.
bool Apply(UPlanetCollisionComponent* Component,Chaos::FTriangleMeshImplicitObjectPtr Mesh,const TArray<FVector>& Positions,const TArray<FColor>& Colors={});
}
