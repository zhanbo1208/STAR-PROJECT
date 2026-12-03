#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "PlanetProxyComponent.generated.h"

namespace SurveyAtmosphere { struct FPlanet; }
class UMaterialInstanceDynamic;
class UPlanetEnvironmentSubsystem;

namespace PlanetOrbit
{
    struct FProfile
    {
        FName BodyId;
        const TCHAR* OpticsKey;
        FVector DemoCenterM;
        FLinearColor Lowland, Highland;
        float NightFloor, MacroContrast, LimbBoost, TerminatorSoftness, MockStyle;
        float RayleighChroma, WeatherOpticalDepth, WeatherDriftPeriodS, WeatherLayerM;
    };

    constexpr TCHAR DataVersion[] = TEXT("1.0");
    constexpr double GalleryDistanceM = 48000000.;
    TArrayView<const FProfile> Profiles();
    const FProfile* FindProfile(FName BodyId);
    const SurveyAtmosphere::FPlanet* FindOptics(const FProfile& Profile);
    FLinearColor BalanceRayleigh(const FLinearColor& Scatter, float Chroma);
    FLinearColor MeridianAlbedo(const FVector& Radial, const FVector& Normal, double HeightM);
}

UCLASS()
class UPlanetProxyComponent : public UProceduralMeshComponent
{
    GENERATED_BODY()

public:
    UPlanetProxyComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
    bool Initialize(const PlanetOrbit::FProfile& Profile, bool bAtmosphere);
    bool RefreshEnvironment(const UPlanetEnvironmentSubsystem& Environment);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* TickFunction) override;
    FName GetBodyId() const { return BodyId; }

private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> OrbitMaterial;
    FName BodyId;
    int32 ProfileIndex = INDEX_NONE;
};
