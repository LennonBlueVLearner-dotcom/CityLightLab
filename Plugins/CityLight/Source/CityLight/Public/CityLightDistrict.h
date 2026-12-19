#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityLightDistrict.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTexture2D;
namespace cl { struct Scene; }
struct FCityLightRuntime;

UENUM(BlueprintType)
enum class ECityBudget : uint8 { One, Two, Four };

UENUM(BlueprintType)
enum class ECityPicker : uint8 { Nearest, Centre, Footprint, Pavement };

UENUM(BlueprintType)
enum class ECityPanelDemo : uint8 { Disabled, Tilted, Overlapping, ThinPosts, FourLayers, Night };

/** Local, axis-aligned district in metres. Translation is supported. */
UCLASS(BlueprintType, Blueprintable)
class CITYLIGHT_API ACityLightDistrict : public AActor
{
    GENERATED_BODY()
public:
    ACityLightDistrict();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    ECityBudget Budget = ECityBudget::Two;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    ECityPicker Picker = ECityPicker::Pavement;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    bool bSeamReduction = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    bool bOcclusion = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    bool bPatternReflections = true;
    /** Enable V3/V4 receivers. Disable to compare against V2 on the same displays. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    bool bUseV3 = true;
    /** Use V4 water shading with the V3 light and visibility data. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects", meta=(EditCondition="bUseV3"))
    bool bUseWaterV4 = true;
    /** Night V4. Keep light identity through hand-offs without screen-space history. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects", meta=(EditCondition="bUseWaterV4 && bUseV3"))
    bool bStabilizeNight = true;
    /** Sub-tile occlusion for explicitly flagged narrow blockers in V3. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    bool bFineShadows = true;
    /** Switches the generated street layout and clears per-instance history. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    bool bGallery = false;
    /** Insert the test screen between the grouped signs and the road. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    bool bBarrier = false;
    /** The rooftop tests and fixed night district override the gallery controls. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight|Effects")
    ECityPanelDemo PanelDemo = ECityPanelDemo::Disabled;

    int32 LayoutId() const
    {
        if (PanelDemo!=ECityPanelDemo::Disabled) return int32(PanelDemo)+2;
        return bGallery?(bBarrier?2:1):0;
    }

    /** Optional 4 x 4 sign atlas, read on BeginPlay. Use 512 x 512, linear color,
     * bilinear filtering, clamp both axes, Never Stream and no virtual texturing.
     * Leave empty for the built-in procedural artwork. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityLight|Effects")
    TObjectPtr<UTexture2D> AtlasOverride;

    /** Optional water map, read the first time V4 is selected. Use 256 x 256
     * linear RGBA8, bilinear, wrap XY, no mipmaps, Never Stream and no VT. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CityLight|Effects")
    TObjectPtr<UTexture2D> WaterOverride;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight", meta=(ClampMin="1", ClampMax="60"))
    float UpdatesPerSecond = 15.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight", meta=(ClampMin="0", ClampMax="1"))
    float Daylight = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight", meta=(ClampMin="0", ClampMax="1"))
    float Wetness = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight", meta=(ClampMin="0.01", ClampMax="4"))
    float Exposure = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    bool bStreetlights = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    bool bSigns = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    bool bNeon = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    bool bVehicleLights = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    bool bDrive = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CityLight")
    float CarX = 9.f;

    /** Redraw after changing an external data source used by Populate. */
    UFUNCTION(BlueprintCallable, Category="CityLight")
    void InvalidateLighting();

protected:
    // Override in C++ for another street. Preserve counts, kinds and source order
    // while running. Inputs in metres relative to this actor; no UE types required.
    virtual void Populate(cl::Scene& OutScene);
private:
    UPROPERTY(VisibleAnywhere, Category="CityLight")
    TObjectPtr<UInstancedStaticMeshComponent> Receivers;
    UPROPERTY(VisibleAnywhere, Category="CityLight")
    TObjectPtr<UInstancedStaticMeshComponent> Emitters;
    UPROPERTY(VisibleAnywhere, Category="CityLight")
    TObjectPtr<UInstancedStaticMeshComponent> Vehicles;
    UPROPERTY(VisibleAnywhere, Category="CityLight")
    TObjectPtr<UInstancedStaticMeshComponent> VehicleEmitters;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> Table;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> AtlasTexture;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> FieldTexture;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> FineTexture;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> WaterTexture;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ReceiverMID;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> GlowMID;
    TSharedPtr<FCityLightRuntime> State;
    void ResetLayout();
    bool BindMaterials(int32 K, int32 Version);
    void Refresh(float Elapsed = 0.f);
};
