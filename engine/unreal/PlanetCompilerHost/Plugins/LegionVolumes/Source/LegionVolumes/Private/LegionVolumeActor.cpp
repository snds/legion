#include "LegionVolumeActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LegionVolumeAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ALegionVolumeActor::ALegionVolumeActor()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
    Box->SetupAttachment(RootComponent);
    Box->SetStaticMesh(Cube.Object);
    Box->SetCastShadow(false);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ALegionVolumeActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Refresh();
}

void ALegionVolumeActor::Refresh()
{
    UMaterialInterface* Base = Volume ? Volume->Material.Get() : nullptr;
    Box->SetVisibility(Base != nullptr);  // No look for this renderer: nothing to draw, rather than a grey cube.
    if (!Base) return;
    Box->SetRelativeScale3D(Volume->HalfSizeUnreal() * UnitSize / 50.0);  // The engine cube is 100 units wide.
    UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
    auto Scale = [&](const TCHAR* Name, float By) { float V = 0.0f; if (Base->GetScalarParameterValue(FName(Name), V)) Mid->SetScalarParameterValue(FName(Name), V * By); };
    Scale(TEXT("Exposure"), Brightness);
    Scale(TEXT("Density"), DustThickness);
    if (const FLegionVolumePalette* P = Volume->Palettes.Find(Palette))
    {
        Mid->SetVectorParameterValue(TEXT("PaletteFirst"), P->First);
        Mid->SetVectorParameterValue(TEXT("PaletteSecond"), P->Second);
        Mid->SetVectorParameterValue(TEXT("PaletteThird"), P->Third);
    }
    Box->SetMaterial(0, Mid);
}
