#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LegionVolumeActor.generated.h"

class ULegionVolumeAsset;
class UStaticMeshComponent;

// Places one imported volume in a level. Drag the asset in, or spawn this and set Volume.
UCLASS()
class LEGIONVOLUMES_API ALegionVolumeActor : public AActor
{
    GENERATED_BODY()
public:
    ALegionVolumeActor();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume") TObjectPtr<ULegionVolumeAsset> Volume;
    // Unreal units per volume unit. The longest side of a volume is 2 units.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume", meta = (ClampMin = "1")) double UnitSize = 1000.0;
    // A palette from the asset. Empty keeps the asset's own choice.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume") FName Palette;
    // These multiply what the asset was authored with.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume", meta = (ClampMin = "0")) float Brightness = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volume", meta = (ClampMin = "0")) float DustThickness = 1.0f;

    // Call after changing any of the above at run time.
    UFUNCTION(BlueprintCallable, Category = "Volume") void Refresh();

    virtual void OnConstruction(const FTransform& Transform) override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Volume") TObjectPtr<UStaticMeshComponent> Box;
};
