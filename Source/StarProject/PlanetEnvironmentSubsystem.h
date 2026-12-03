#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "SurveyCoordinates.h"
#include "SurveyCloudForcing.h"
#include "SurveyEnvironmentClock.h"
#include "SurveyOpticalPath.h"
#include "SurveyWeather.h"
#include "PlanetEnvironmentSubsystem.generated.h"

class ASurveyPlanet;
class ASurveyStar;
struct FSurveyEnvironmentSave;

// A read-only view of one body-fixed point. All vectors are in that body's axes.
struct FSurveyEnvironmentSample
{
    ESurveyBodyId Body = ESurveyBodyId::Unknown;
    FVector LocalCm = FVector::ZeroVector;
    FVector SunDirection = FVector::ZeroVector;
    double RadiusKm = 0., HeightM = 0., Seconds = 0., WeatherSeconds = 0.;
    SurveyEnvironment::FSolarAngles Solar{};
    SurveyAtmosphere::FSample Equilibrium;
    SurveyWeather::FReading Weather;
    SurveyAtmosphere::FOptics Optics{};
    double AerosolKgM2 = 0., GreenExtinctionPerKm = 0.;
    double PlanetMeanDustDepth = 0., NativeDustScale = 1., RegionalHazeExcessPerM = 0.;
    // Empty for a transparent path. Assumes uniform local extinction and 2% contrast.
    TOptional<double> VisibilityKm;
    // Regional presentation inputs. Only Meridian has an authored cloud deck.
    double CloudBaseKm = 0., CloudTopKm = 0., CoverageProxy = 0., CloudDensityMultiplier = 0.;
};

UCLASS()
class UPlanetEnvironmentSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

    static ESurveyBodyId BodyAtProfile(int32 Index);
    bool Sample(ESurveyBodyId Body, const FVector& LocalCm, FSurveyEnvironmentSample& Out) const;
    // Straight segment between body-fixed positions in cm, sampled in the current weather state.
    SurveyAtmosphere::FGreenPathResult SampleGreenPath(ESurveyBodyId Body, const FVector& StartLocalCm,
        const FVector& EndLocalCm, int32 Panels = 32) const;
    FVector MeridianLocalCm(const FVector& WorldCm) const;
    FSurveyCloudForcing MeridianCloudForcing() const;
    void BindMeridianSky(ASurveyStar& Star, ASurveyPlanet& Planet);
    bool SetRate(double Rate) { return Clock.SetRate(Rate); }
    double Seconds() const { return Clock.Seconds(); }
    double Rate() const { return Clock.Rate(); }
    void ResetEnvironment();
    void Capture(FSurveyEnvironmentSave& Out) const;
    bool Restore(const FSurveyEnvironmentSave& In);
private:
    SurveyEnvironment::FClock Clock;
    SurveyWeather::FGlobe Globes[SurveyAtmosphere::PlanetCount];
    double MeanDustDepth[SurveyAtmosphere::PlanetCount]{};
    FVector MeridianDeckDriftKm = FVector::ZeroVector;
    FVector MeridianDeckWindMS() const;
    double NativeDustScale(int32 ProfileIndex) const;
    FVector EpochSun = FVector::XAxisVector;
    FVector SceneEpochSun = FVector::XAxisVector;
    bool bUseSavedEpochSun = false;
    double StellarDistanceCm = 0.;
    TWeakObjectPtr<ASurveyStar> MeridianStar;
    TWeakObjectPtr<ASurveyPlanet> MeridianPlanet;
    void UpdateMeridianSky();
    void UpdateMeanAerosol();
};
