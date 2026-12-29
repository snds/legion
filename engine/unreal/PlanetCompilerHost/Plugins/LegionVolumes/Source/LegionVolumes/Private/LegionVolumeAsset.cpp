#include "LegionVolumeAsset.h"

#include "EditorFramework/AssetImportData.h"
#include "Engine/VolumeTexture.h"
#include "Materials/MaterialInterface.h"
#include "UObject/AssetRegistryTagsContext.h"

const FLegionVolumeGrid* ULegionVolumeAsset::FindGridWithRole(FName Role) const
{
    return Grids.FindByPredicate([&](const FLegionVolumeGrid& G) { return G.Channels.ContainsByPredicate([&](const FLegionVolumeChannel& C) { return C.Role == Role; }); });
}

void ULegionVolumeAsset::PostInitProperties()
{
#if WITH_EDITORONLY_DATA
    if (!HasAnyFlags(RF_ClassDefaultObject | RF_NeedLoad)) AssetImportData = NewObject<UAssetImportData>(this, TEXT("AssetImportData"));
#endif
    Super::PostInitProperties();
}

#if WITH_EDITOR
void ULegionVolumeAsset::GetAssetRegistryTags(FAssetRegistryTagsContext Context) const
{
    // Lets the editor find the asset by its source file, for reimport.
    if (AssetImportData) Context.AddTag(FAssetRegistryTag(SourceFileTagName(), AssetImportData->GetSourceData().ToJson(), FAssetRegistryTag::TT_Hidden));
    Super::GetAssetRegistryTags(Context);
}
#endif
