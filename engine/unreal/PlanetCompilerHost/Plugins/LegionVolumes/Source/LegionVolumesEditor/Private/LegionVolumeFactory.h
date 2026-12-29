#pragma once

#include "ActorFactories/ActorFactory.h"
#include "CoreMinimal.h"
#include "EditorReimportHandler.h"
#include "Factories/Factory.h"
#include "LegionVolumeFactory.generated.h"

class ULegionVolumeAsset;

// Imports any file type that has a registered reader.
UCLASS()
class ULegionVolumeFactory : public UFactory, public FReimportHandler
{
    GENERATED_BODY()
public:
    ULegionVolumeFactory();
    static void RefreshFormats();  // Call when the list of readers changes.

    virtual bool FactoryCanImport(const FString& Filename) override;
    virtual UObject* FactoryCreateFile(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, const FString& Filename, const TCHAR* Parms, FFeedbackContext* Warn, bool& bOutOperationCanceled) override;

    virtual bool CanReimport(UObject* Obj, TArray<FString>& OutFilenames) override;
    virtual void SetReimportPaths(UObject* Obj, const TArray<FString>& NewReimportPaths) override;
    virtual EReimportResult::Type Reimport(UObject* Obj) override;
    virtual int32 GetPriority() const override { return ImportPriority; }

private:
    static bool Fill(ULegionVolumeAsset& Asset, const FString& Filename, FFeedbackContext* Warn);
};

// Lets an imported volume be dragged from the Content Browser into a level.
UCLASS()
class ULegionVolumeActorFactory : public UActorFactory
{
    GENERATED_BODY()
public:
    ULegionVolumeActorFactory();
    virtual bool CanCreateActorFrom(const FAssetData& AssetData, FText& OutErrorMsg) override;
    virtual void PostSpawnActor(UObject* Asset, AActor* NewActor) override;
    virtual UObject* GetAssetFromActorInstance(AActor* ActorInstance) override;
};
