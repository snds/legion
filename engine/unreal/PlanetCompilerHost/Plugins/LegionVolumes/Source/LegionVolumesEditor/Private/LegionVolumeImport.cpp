#include "LegionVolumeImport.h"

#include "Engine/VolumeTexture.h"
#include "LegionVolumeFactory.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
TMap<FString, TSharedRef<ILegionVolumeReader>>& Readers() { static TMap<FString, TSharedRef<ILegionVolumeReader>> Map; return Map; }
TMap<FName, TSharedRef<ILegionVolumeLook>>& Looks() { static TMap<FName, TSharedRef<ILegionVolumeLook>> Map; return Map; }
}

const FLegionVolumeSourceGrid* FLegionVolumeSource::FindRole(FName Role, TArray<int32>& At) const
{
    At.Reset();
    for (const FLegionVolumeSourceGrid& G : Grids)
    {
        for (int32 I = 0; I < G.Channels.Num(); I++) if (G.Channels[I].Role == Role) At.Add(I);
        if (!At.IsEmpty()) return &G;
    }
    return nullptr;
}

namespace LegionVolumes
{
void RegisterReader(TSharedRef<ILegionVolumeReader> Reader)
{
    const FString Key = Reader->Extension().ToLower();
    Readers().Emplace(Key, Reader);
    ULegionVolumeFactory::RefreshFormats();
}
void UnregisterReader(const FString& Extension)
{
    Readers().Remove(Extension.ToLower());
    ULegionVolumeFactory::RefreshFormats();
}
void RegisterLook(TSharedRef<ILegionVolumeLook> Look) { Looks().Emplace(Look->Renderer(), Look); }
void UnregisterLook(FName Renderer) { Looks().Remove(Renderer); }

TSharedPtr<ILegionVolumeReader> FindReader(const FString& Extension)
{
    const TSharedRef<ILegionVolumeReader>* R = Readers().Find(Extension.ToLower());
    return R ? TSharedPtr<ILegionVolumeReader>(*R) : nullptr;
}
TSharedPtr<ILegionVolumeLook> FindLook(FName Renderer)
{
    const TSharedRef<ILegionVolumeLook>* L = Looks().Find(Renderer);
    return L ? TSharedPtr<ILegionVolumeLook>(*L) : nullptr;
}
TArray<FString> ReaderFormats()
{
    TArray<FString> Out;
    for (const auto& R : Readers()) Out.Add(R.Key + TEXT(";") + R.Value->Description());
    return Out;
}

UVolumeTexture* MakeTexture(UObject* Outer, const FString& Name, TConstArrayView64<uint8> Bytes, int32 Channels, FIntVector Size, FName Wrap, bool bLinear)
{
    const int64 Cells = int64(Size.X) * Size.Y * Size.Z;
    if (Channels < 1 || Channels > 4 || Cells <= 0 || Bytes.Num() != Cells * Channels) return nullptr;
    TArray64<uint8> Bgra;
    Bgra.SetNumUninitialized(Cells * 4);
    for (int64 I = 0; I < Cells; I++)  // Unreal's source format stores blue first.
    {
        const uint8* In = Bytes.GetData() + I * Channels;
        uint8* Out = Bgra.GetData() + I * 4;
        Out[2] = In[0];
        Out[1] = Channels > 1 ? In[1] : 0;
        Out[0] = Channels > 2 ? In[2] : 0;
        Out[3] = Channels > 3 ? In[3] : 255;
    }
    // Reuse the object on reimport, so everything pointing at it keeps working.
    UVolumeTexture* T = FindObject<UVolumeTexture>(Outer, *Name);
    if (!T) T = NewObject<UVolumeTexture>(Outer, *Name, RF_Public | RF_Transactional);
    T->PreEditChange(nullptr);
    T->Source.Init(Size.X, Size.Y, Size.Z, 1, TSF_BGRA8, Bgra.GetData());
    T->SRGB = false;
    T->CompressionSettings = TC_VectorDisplacementmap;  // Uncompressed bytes. Block compression would show in the log curve.
    T->MipGenSettings = TMGS_NoMipmaps;
    T->NeverStream = true;
    T->Filter = bLinear ? TF_Bilinear : TF_Nearest;
    T->AddressMode = Wrap == TEXT("repeat") ? TA_Wrap : Wrap == TEXT("mirror") ? TA_Mirror : TA_Clamp;
    T->PostEditChange();
    return T;
}

bool FillAsset(const FLegionVolumeSource& Source, ULegionVolumeAsset& Asset, FString& Error, FString& Warning)
{
    Asset.Id = Source.Id;
    Asset.DisplayName = Source.DisplayName;
    Asset.Kind = Source.Kind;
    Asset.Note = Source.Note;
    Asset.Credit = Source.Credit;
    Asset.Renderer = Source.Renderer;
    Asset.HalfSize = FVector(Source.Half);
    Asset.SettingsJson.Reset();
    if (Source.Settings.IsValid())
    {
        const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Asset.SettingsJson);
        FJsonSerializer::Serialize(Source.Settings.ToSharedRef(), Writer);
    }
    Asset.Grids.Reset();
    Asset.Palettes.Reset();
    Asset.Material = nullptr;
    for (const FLegionVolumeSourceGrid& G : Source.Grids)
    {
        FLegionVolumeGrid& Out = Asset.Grids.AddDefaulted_GetRef();
        Out.Name = G.Name; Out.Size = G.Size; Out.Wrap = G.Wrap; Out.Channels = G.Channels;
        Out.Texture = MakeTexture(&Asset, TEXT("Grid_") + G.Name.ToString(), G.Data, G.Channels.Num(), G.Size, G.Wrap);
        if (!Out.Texture) { Error = FString::Printf(TEXT("grid %s does not match its size and channels"), *G.Name.ToString()); return false; }
    }
    if (const TSharedPtr<ILegionVolumeLook> Look = FindLook(Source.Renderer)) return Look->Build(Source, Asset, Error);
    Warning = FString::Printf(TEXT("no look is registered for renderer \"%s\". The grids were imported and can be used by other materials."), *Source.Renderer.ToString());
    return true;
}
}
