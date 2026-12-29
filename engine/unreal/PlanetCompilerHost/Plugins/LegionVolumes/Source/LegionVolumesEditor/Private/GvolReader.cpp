#include "GvolReader.h"

#include "Misc/Compression.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
constexpr int32 MaxSide = 2048;  // The largest volume texture Unreal allows.

bool ReadVector(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, FVector3f& Out)
{
    const TArray<TSharedPtr<FJsonValue>>* V = nullptr;
    if (!O->TryGetArrayField(Key, V) || V->Num() != 3) return false;
    for (int32 I = 0; I < 3; I++) { double N = 0.0; if (!(*V)[I]->TryGetNumber(N)) return false; Out[I] = float(N); }
    return true;
}

// Undoes toPlanes(): one plane per channel, each byte the difference from its left neighbour.
void FromPlanes(const TArray64<uint8>& In, int32 Channels, int32 Nx, TArray64<uint8>& Out)
{
    const int64 N = In.Num() / Channels;
    Out.SetNumUninitialized(In.Num());
    int64 Q = 0;
    for (int32 C = 0; C < Channels; C++)
    {
        uint8 Prev = 0;
        for (int64 I = 0; I < N; I++)
        {
            if (I % Nx == 0) Prev = 0;
            Prev = uint8(Prev + In[Q++]);
            Out[I * Channels + C] = Prev;
        }
    }
}

bool ReadGrid(const TSharedPtr<FJsonObject>& J, TConstArrayView64<uint8> File, int64& Offset, FLegionVolumeSourceGrid& G, FString& Error)
{
    FString Name, Wrap = TEXT("clamp");
    FVector3f Size; int64 Bytes = 0;
    const TArray<TSharedPtr<FJsonValue>>* Channels = nullptr;
    if (!J->TryGetStringField(TEXT("name"), Name) || !ReadVector(J, TEXT("size"), Size) || !J->TryGetNumberField(TEXT("bytes"), Bytes) || !J->TryGetArrayField(TEXT("channels"), Channels))
    { Error = TEXT("a grid is missing its name, size, bytes or channels"); return false; }
    J->TryGetStringField(TEXT("wrap"), Wrap);
    G.Name = FName(Name); G.Wrap = FName(Wrap); G.Size = FIntVector(Size.X, Size.Y, Size.Z);
    if (Size.GetMin() < 1.0f || Size.GetMax() > MaxSide) { Error = FString::Printf(TEXT("grid %s has an unusable size"), *Name); return false; }
    if (Channels->Num() < 1 || Channels->Num() > 4) { Error = FString::Printf(TEXT("grid %s must have 1 to 4 channels"), *Name); return false; }
    for (const TSharedPtr<FJsonValue>& V : *Channels)
    {
        const TSharedPtr<FJsonObject>* C = nullptr;
        FString Cn, Role, Code; double Min = 0.0, Max = 0.0;
        if (!V->TryGetObject(C) || !(*C)->TryGetStringField(TEXT("name"), Cn) || !(*C)->TryGetStringField(TEXT("role"), Role) || !(*C)->TryGetStringField(TEXT("code"), Code) || !(*C)->TryGetNumberField(TEXT("max"), Max))
        { Error = FString::Printf(TEXT("a channel of grid %s is missing its name, role, code or max"), *Name); return false; }
        (*C)->TryGetNumberField(TEXT("min"), Min);
        if (Code != TEXT("log") && Code != TEXT("linear")) { Error = FString::Printf(TEXT("channel %s uses unknown code %s"), *Cn, *Code); return false; }
        FLegionVolumeChannel& Out = G.Channels.AddDefaulted_GetRef();
        Out.Name = FName(Cn); Out.Role = FName(Role); Out.Code = FName(Code); Out.Min = float(Min); Out.Max = float(Max);
    }
    const int64 Want = G.CellCount() * G.Channels.Num();
    if (Bytes <= 0 || Bytes > File.Num() - Offset) { Error = FString::Printf(TEXT("the file ends inside grid %s"), *Name); return false; }
    if (Want > MAX_int32) { Error = FString::Printf(TEXT("grid %s is over 2 GB"), *Name); return false; }
    TArray64<uint8> Raw;
    Raw.SetNumUninitialized(Want);
    if (!FCompression::UncompressMemory(NAME_Zlib, Raw.GetData(), Want, File.GetData() + Offset, Bytes))
    { Error = FString::Printf(TEXT("grid %s is damaged"), *Name); return false; }
    Offset += Bytes;
    FromPlanes(Raw, G.Channels.Num(), G.Size.X, G.Data);
    return true;
}
}

bool FGvolReader::Read(TConstArrayView64<uint8> File, FLegionVolumeSource& Out, FString& Error) const
{
    if (File.Num() < 8 || FMemory::Memcmp(File.GetData(), "GVOL", 4) != 0) { Error = TEXT("not a .gvol file"); return false; }
    const int64 HeaderBytes = int64(File[4]) | int64(File[5]) << 8 | int64(File[6]) << 16 | int64(File[7]) << 24;
    if (HeaderBytes > File.Num() - 8) { Error = TEXT("the file ends inside its header"); return false; }
    const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(File.GetData() + 8), int32(HeaderBytes));
    TSharedPtr<FJsonObject> H;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(Text.Length(), Text.Get())), H) || !H.IsValid()) { Error = TEXT("the header is damaged"); return false; }
    int32 Version = 0;
    H->TryGetNumberField(TEXT("version"), Version);
    if (Version != 2) { Error = FString::Printf(TEXT(".gvol version %d is not supported. Bake it again."), Version); return false; }
    FString Renderer;
    if (!H->TryGetStringField(TEXT("id"), Out.Id) || !H->TryGetStringField(TEXT("renderer"), Renderer) || !ReadVector(H, TEXT("half"), Out.Half) || Out.Half.GetMin() <= 0.0f)
    { Error = TEXT("the header is missing its id, renderer or half size"); return false; }
    Out.Renderer = FName(Renderer);
    Out.DisplayName = Out.Id;
    H->TryGetStringField(TEXT("name"), Out.DisplayName);
    H->TryGetStringField(TEXT("kind"), Out.Kind);
    H->TryGetStringField(TEXT("note"), Out.Note);
    H->TryGetStringField(TEXT("credit"), Out.Credit);
    const TSharedPtr<FJsonObject>* Settings = nullptr;
    if (H->TryGetObjectField(TEXT("settings"), Settings)) Out.Settings = *Settings;
    const TArray<TSharedPtr<FJsonValue>>* Grids = nullptr;
    if (!H->TryGetArrayField(TEXT("grids"), Grids) || Grids->IsEmpty()) { Error = TEXT("the file holds no grids"); return false; }
    int64 Offset = 8 + HeaderBytes;
    for (const TSharedPtr<FJsonValue>& V : *Grids)
    {
        const TSharedPtr<FJsonObject>* J = nullptr;
        if (!V->TryGetObject(J)) { Error = TEXT("the header is damaged"); return false; }
        if (!ReadGrid(*J, File, Offset, Out.Grids.AddDefaulted_GetRef(), Error)) return false;
    }
    return true;
}
