#include "LegionVolumeFactory.h"

#include "AssetRegistry/AssetData.h"
#include "EditorFramework/AssetImportData.h"
#include "LegionVolumeActor.h"
#include "LegionVolumeAsset.h"
#include "LegionVolumeImport.h"
#include "Misc/FeedbackContext.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace LegionVolumes { TArray<FString> ReaderFormats(); }

ULegionVolumeFactory::ULegionVolumeFactory()
{
    SupportedClass = ULegionVolumeAsset::StaticClass();
    bCreateNew = false;
    bEditorImport = true;
    Formats = LegionVolumes::ReaderFormats();
}

void ULegionVolumeFactory::RefreshFormats()
{
    if (UObjectInitialized() && !IsEngineExitRequested()) GetMutableDefault<ULegionVolumeFactory>()->Formats = LegionVolumes::ReaderFormats();
}

bool ULegionVolumeFactory::FactoryCanImport(const FString& Filename) { return LegionVolumes::FindReader(FPaths::GetExtension(Filename)).IsValid(); }

bool ULegionVolumeFactory::Fill(ULegionVolumeAsset& Asset, const FString& Filename, FFeedbackContext* Warn)
{
    const TSharedPtr<ILegionVolumeReader> Reader = LegionVolumes::FindReader(FPaths::GetExtension(Filename));
    TArray64<uint8> File; FLegionVolumeSource Source; FString Error, Warning;
    // Read the whole file before touching the asset, so a damaged file cannot spoil a good one on reimport.
    if (!Reader) Error = TEXT("no reader for this file type");
    else if (!FFileHelper::LoadFileToArray(File, *Filename)) Error = TEXT("cannot read the file");
    else if (Reader->Read(File, Source, Error))
    {
        Asset.Modify();
        LegionVolumes::FillAsset(Source, Asset, Error, Warning);
    }
    if (Warn && !Warning.IsEmpty()) Warn->Logf(ELogVerbosity::Warning, TEXT("%s: %s"), *Filename, *Warning);
    if (Error.IsEmpty()) return true;
    if (Warn) Warn->Logf(ELogVerbosity::Error, TEXT("%s: %s"), *Filename, *Error);
    return false;
}

UObject* ULegionVolumeFactory::FactoryCreateFile(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, const FString& Filename, const TCHAR* Parms, FFeedbackContext* Warn, bool& bOutOperationCanceled)
{
    bOutOperationCanceled = false;
    ULegionVolumeAsset* Asset = NewObject<ULegionVolumeAsset>(InParent, InClass, InName, Flags);
    if (!Fill(*Asset, Filename, Warn)) { Asset->ClearFlags(RF_Public | RF_Standalone); Asset->MarkAsGarbage(); return nullptr; }
    Asset->AssetImportData->Update(Filename);
    return Asset;
}

bool ULegionVolumeFactory::CanReimport(UObject* Obj, TArray<FString>& OutFilenames)
{
    const ULegionVolumeAsset* Asset = Cast<ULegionVolumeAsset>(Obj);
    if (!Asset || !Asset->AssetImportData) return false;
    Asset->AssetImportData->ExtractFilenames(OutFilenames);
    return true;
}

void ULegionVolumeFactory::SetReimportPaths(UObject* Obj, const TArray<FString>& NewReimportPaths)
{
    if (ULegionVolumeAsset* Asset = Cast<ULegionVolumeAsset>(Obj); Asset && NewReimportPaths.Num() == 1) Asset->AssetImportData->UpdateFilenameOnly(NewReimportPaths[0]);
}

EReimportResult::Type ULegionVolumeFactory::Reimport(UObject* Obj)
{
    ULegionVolumeAsset* Asset = Cast<ULegionVolumeAsset>(Obj);
    if (!Asset || !Asset->AssetImportData) return EReimportResult::Failed;
    const FString Filename = Asset->AssetImportData->GetFirstFilename();
    if (!FPaths::FileExists(Filename) || !Fill(*Asset, Filename, GWarn)) return EReimportResult::Failed;
    Asset->AssetImportData->Update(Filename);
    Asset->PostEditChange();
    Asset->MarkPackageDirty();
    return EReimportResult::Succeeded;
}

ULegionVolumeActorFactory::ULegionVolumeActorFactory()
{
    DisplayName = NSLOCTEXT("LegionVolumes", "VolumeActor", "Legion Volume");
    NewActorClass = ALegionVolumeActor::StaticClass();
}

bool ULegionVolumeActorFactory::CanCreateActorFrom(const FAssetData& AssetData, FText& OutErrorMsg)
{
    if (AssetData.IsValid() && AssetData.IsInstanceOf(ULegionVolumeAsset::StaticClass())) return true;
    OutErrorMsg = NSLOCTEXT("LegionVolumes", "NeedsVolume", "Choose an imported volume first.");
    return false;
}

void ULegionVolumeActorFactory::PostSpawnActor(UObject* Asset, AActor* NewActor)
{
    Super::PostSpawnActor(Asset, NewActor);
    ALegionVolumeActor* Actor = CastChecked<ALegionVolumeActor>(NewActor);
    Actor->Volume = Cast<ULegionVolumeAsset>(Asset);
    Actor->Refresh();
}

UObject* ULegionVolumeActorFactory::GetAssetFromActorInstance(AActor* ActorInstance)
{
    const ALegionVolumeActor* Actor = Cast<ALegionVolumeActor>(ActorInstance);
    return Actor ? Actor->Volume.Get() : nullptr;
}
