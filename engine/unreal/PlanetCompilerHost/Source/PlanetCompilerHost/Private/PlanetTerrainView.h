#pragma once
#include "PlanetTerrainData.h"

// Plain values copied from an actual view submission. No viewport or UObject is
// dereferenced by preparation workers.
struct FPlanetTerrainView
{
    FVector Position=FVector::ZeroVector,Right=FVector(1,0,0),Up=FVector(0,1,0),Forward=FVector(0,0,-1);
    int32 Width=64,Height=64;
    double FocalX=32,FocalY=32,PrincipalX=32,PrincipalY=32,NearM=.01;
};
struct FPlanetTerrainViewPolicy
{
    double Target=1.5,Merge=.7,Pin=0;
};
class FPlanetTerrainViewCatalog;
struct FPlanetTerrainViewPlan
{
    TArray<FString> Keys;
    FString Id,Transfer;
    TSharedPtr<FJsonObject> Evaluation;
};

bool CreateTerrainViewCatalog(const FTerrainRequest& Source,TSharedPtr<const FPlanetTerrainViewCatalog,ESPMode::ThreadSafe>& Out,FString& Error);
bool PlanTerrainView(const FPlanetTerrainViewCatalog& Catalog,const FPlanetTerrainView& View,const FPlanetTerrainViewPolicy& Policy,const TArray<FString>& Previous,FPlanetTerrainViewPlan& Out,FString& Error);
bool EvaluateTerrainView(const FPlanetTerrainViewCatalog& Catalog,const FPlanetTerrainView& View,const FPlanetTerrainViewPolicy& Policy,const TArray<FString>& Keys,TSharedPtr<FJsonObject>& Out,FString& Error);
bool ValidateTerrainViewOutput(const FString& Output,const FString& Transfer,const FTerrainRequest& Request,const FPlanetTerrainViewCatalog& Catalog,TSharedPtr<const FTerrainData,ESPMode::ThreadSafe>& Out,FString& Error,const std::atomic<bool>* Cancel,double Deadline);
TSharedRef<FJsonObject> TerrainViewJson(const FPlanetTerrainView& View);
TSharedRef<FJsonObject> TerrainPolicyJson(const FPlanetTerrainViewPolicy& Policy);
TSharedRef<FJsonObject> TerrainViewCatalogJson(const FPlanetTerrainViewCatalog& Catalog);
