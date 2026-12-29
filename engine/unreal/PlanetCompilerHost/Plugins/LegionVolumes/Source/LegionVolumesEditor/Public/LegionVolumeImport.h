#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "LegionVolumeAsset.h"

class UMaterial;
class UMaterialInstanceConstant;
class UVolumeTexture;

// The importer has two slots, so it can grow without being rewritten:
//
//   reader  file bytes -> FLegionVolumeSource. Add one for a new FILE TYPE.
//   look    FLegionVolumeSource -> a material on the asset. Add one for a new way of DRAWING.
//
// They meet only at FLegionVolumeSource: named grids whose channels say what they mean. A technique
// brought over from the browser usually needs just a look, because its baker can write .gvol.

// One grid, as interleaved bytes.
struct LEGIONVOLUMESEDITOR_API FLegionVolumeSourceGrid
{
    FName Name;
    FIntVector Size = FIntVector::ZeroValue;
    FName Wrap = TEXT("clamp");  // clamp, repeat or mirror
    TArray<FLegionVolumeChannel> Channels;
    TArray64<uint8> Data;

    int64 CellCount() const { return int64(Size.X) * Size.Y * Size.Z; }
};

struct LEGIONVOLUMESEDITOR_API FLegionVolumeSource
{
    FString Id, DisplayName, Kind, Note, Credit;
    FName Renderer;
    FVector3f Half = FVector3f::OneVector;  // File axes: right-handed, Y up.
    TSharedPtr<FJsonObject> Settings;       // Belongs to the look named by Renderer.
    TArray<FLegionVolumeSourceGrid> Grids;

    // The first grid holding this role, and the indexes of its channels.
    const FLegionVolumeSourceGrid* FindRole(FName Role, TArray<int32>& At) const;
};

class LEGIONVOLUMESEDITOR_API ILegionVolumeReader
{
public:
    virtual ~ILegionVolumeReader() = default;
    virtual FString Extension() const = 0;    // Without the dot.
    virtual FString Description() const = 0;  // Shown in the import dialog.
    virtual bool Read(TConstArrayView64<uint8> File, FLegionVolumeSource& Out, FString& Error) const = 0;
};

class LEGIONVOLUMESEDITOR_API ILegionVolumeLook
{
public:
    virtual ~ILegionVolumeLook() = default;
    virtual FName Renderer() const = 0;
    // Grids and their textures are already on the asset. Set Material, and Palettes if there are any.
    virtual bool Build(const FLegionVolumeSource& Source, ULegionVolumeAsset& Asset, FString& Error) const = 0;
};

namespace LegionVolumes
{
// Call from a module's StartupModule. A later registration replaces an earlier one of the same name.
LEGIONVOLUMESEDITOR_API void RegisterReader(TSharedRef<ILegionVolumeReader> Reader);
LEGIONVOLUMESEDITOR_API void UnregisterReader(const FString& Extension);
LEGIONVOLUMESEDITOR_API void RegisterLook(TSharedRef<ILegionVolumeLook> Look);
LEGIONVOLUMESEDITOR_API void UnregisterLook(FName Renderer);
LEGIONVOLUMESEDITOR_API TSharedPtr<ILegionVolumeReader> FindReader(const FString& Extension);
LEGIONVOLUMESEDITOR_API TSharedPtr<ILegionVolumeLook> FindLook(FName Renderer);

// Fills an asset from a source: textures for every grid, then the look. An unknown renderer is a
// warning, not an error. Safe to call again on the same asset.
LEGIONVOLUMESEDITOR_API bool FillAsset(const FLegionVolumeSource& Source, ULegionVolumeAsset& Asset, FString& Error, FString& Warning);

// For looks. Makes or refills a texture that lives inside Outer. Bytes hold 1 to 4 channels.
LEGIONVOLUMESEDITOR_API UVolumeTexture* MakeTexture(UObject* Outer, const FString& Name, TConstArrayView64<uint8> Bytes, int32 Channels, FIntVector Size, FName Wrap, bool bLinear = true);
}
