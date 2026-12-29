#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LegionVolumeAsset.generated.h"

class UAssetImportData;
class UMaterialInterface;
class UVolumeTexture;

// What one byte channel of a grid holds. Code "log" and "linear" are defined in labs/volume-lab/src/format.mjs.
USTRUCT(BlueprintType)
struct LEGIONVOLUMES_API FLegionVolumeChannel
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FName Name;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FName Role;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FName Code;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") float Min = 0.0f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") float Max = 1.0f;
};

// Channels are stored in R, G, B, A order.
USTRUCT(BlueprintType)
struct LEGIONVOLUMES_API FLegionVolumeGrid
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FName Name;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FIntVector Size = FIntVector::ZeroValue;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FName Wrap;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") TArray<FLegionVolumeChannel> Channels;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") TObjectPtr<UVolumeTexture> Texture;
};

// One colour per emitter.
USTRUCT(BlueprintType)
struct LEGIONVOLUMES_API FLegionVolumePalette
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume") FLinearColor First = FLinearColor::White;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume") FLinearColor Second = FLinearColor::White;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume") FLinearColor Third = FLinearColor::White;
};

// One imported volume. The grids are always here. Material is filled in by the look registered for
// Renderer; with no such look it stays empty and the grids can still be used by any other material.
UCLASS(BlueprintType)
class LEGIONVOLUMES_API ULegionVolumeAsset final : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FString Id;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FString DisplayName;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FString Kind;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume", meta = (MultiLine = true)) FString Note;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume", meta = (MultiLine = true)) FString Credit;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FName Renderer;
    // Half-size of the box in volume units, in the file's own axes (right-handed, Y up).
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") FVector HalfSize = FVector::OneVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volume") TArray<FLegionVolumeGrid> Grids;
    // The renderer's own settings, exactly as the file had them.
    UPROPERTY() FString SettingsJson;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look") TObjectPtr<UMaterialInterface> Material;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look") TMap<FName, FLegionVolumePalette> Palettes;

#if WITH_EDITORONLY_DATA
    UPROPERTY(VisibleAnywhere, Instanced, Category = "Import") TObjectPtr<UAssetImportData> AssetImportData;
#endif

    // The first grid with a channel of this role, or null.
    const FLegionVolumeGrid* FindGridWithRole(FName Role) const;

    // The file is right-handed with Y up, Unreal is left-handed with Z up: file (x, y, z) = Unreal (Y, Z, -X).
    static FVector ToUnreal(const FVector& P) { return FVector(-P.Z, P.X, P.Y); }
    FVector HalfSizeUnreal() const { return FVector(HalfSize.Z, HalfSize.X, HalfSize.Y); }

    virtual void PostInitProperties() override;
#if WITH_EDITOR
    virtual void GetAssetRegistryTags(FAssetRegistryTagsContext Context) const override;
#endif
};
