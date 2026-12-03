#include "PlanetEnvironmentSubsystem.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "SurveyWorld.h"

namespace
{
constexpr ESurveyBodyId EnvironmentBodies[] = {
    ESurveyBodyId::Meridian, ESurveyBodyId::Ferrum, ESurveyBodyId::Rime, ESurveyBodyId::Cinder
};
static_assert(UE_ARRAY_COUNT(EnvironmentBodies) == SurveyAtmosphere::PlanetCount);

int32 ProfileIndexFor(ESurveyBodyId Body)
{
    for (int32 I = 0; I < UE_ARRAY_COUNT(EnvironmentBodies); ++I)
        if (EnvironmentBodies[I] == Body) return I;
    return INDEX_NONE;
}

FAutoConsoleCommandWithWorldAndArgs EnvironmentRateCommand(
    TEXT("Star.Environment.Rate"), TEXT("Set simulated seconds per game second; 0 pauses the environment."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        auto* Environment = World ? World->GetSubsystem<UPlanetEnvironmentSubsystem>() : nullptr;
        if (!Environment || Args.Num() != 1 || !Args[0].IsNumeric()
            || !Environment->SetRate(FCString::Atod(*Args[0])))
            UE_LOG(LogTemp, Warning, TEXT("Star.Environment.Rate expects a number from 0 to 3600."));
    }));
}

bool UPlanetEnvironmentSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UPlanetEnvironmentSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    SceneEpochSun = ASurveyStar::InitialPosition().GetSafeNormal();
    ResetEnvironment();
}

void UPlanetEnvironmentSubsystem::ResetEnvironment()
{
    Clock = SurveyEnvironment::FClock{};
    bUseSavedEpochSun = false;
    EpochSun = SceneEpochSun;
    MeridianDeckDriftKm = FVector::ZeroVector;
    for (int32 I = 0; I < UE_ARRAY_COUNT(EnvironmentBodies); ++I)
        Globes[I].Initialize(I);
    UpdateMeanAerosol();
    UpdateMeridianSky();
}

TStatId UPlanetEnvironmentSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UPlanetEnvironmentSubsystem, STATGROUP_Tickables);
}

ESurveyBodyId UPlanetEnvironmentSubsystem::BodyAtProfile(int32 Index)
{
    return Index >= 0 && Index < UE_ARRAY_COUNT(EnvironmentBodies) ? EnvironmentBodies[Index] : ESurveyBodyId::Unknown;
}

void UPlanetEnvironmentSubsystem::Tick(float DeltaTime)
{
    if (!GetWorld()->HasBegunPlay() || GetWorld()->IsPaused()) return;
    const int Steps = Clock.Advance(DeltaTime, [this](double Dt, double Midpoint)
    {
        MeridianDeckDriftKm += MeridianDeckWindMS() * (.001 * Dt);
        for (int32 I = 0; I < UE_ARRAY_COUNT(EnvironmentBodies); ++I)
            Globes[I].Step(Dt, SurveyWeather::SunAt(I, Midpoint, EpochSun));
    });
    if (Steps > 0) UpdateMeanAerosol();
    UpdateMeridianSky();
}

FVector UPlanetEnvironmentSubsystem::MeridianLocalCm(const FVector& WorldCm) const
{
    const auto* Planet = MeridianPlanet.Get();
    return Planet ? Planet->GetActorTransform().InverseTransformPositionNoScale(WorldCm) : WorldCm;
}

FVector UPlanetEnvironmentSubsystem::MeridianDeckWindMS() const
{
    constexpr double HeightM = 500. * (FSurveyCloudForcing::BaseKm + FSurveyCloudForcing::TopKm);
    return Globes[0].ReadAtAltitude(FSurveyCloudForcing::AnchorUp(), HeightM).Wind;
}

FSurveyCloudForcing UPlanetEnvironmentSubsystem::MeridianCloudForcing() const
{
    FSurveyCloudForcing Out;
    Out.Seconds = Clock.Seconds();
    const FVector Wind = MeridianDeckWindMS();
    // Integrate a piecewise-constant velocity in the same body frame as the noise.
    const double SubstepSeconds = Out.Seconds - Clock.CompletedSteps() * SurveyEnvironment::FClock::StepSeconds;
    Out.DriftKm = MeridianDeckDriftKm + Wind * (.001 * SubstepSeconds);
    const FVector Up = FSurveyCloudForcing::AnchorUp(), East = SurveyWeather::EastAt(Up);
    Out.EastMS = Wind.Dot(East);
    Out.NorthMS = Wind.Dot(FVector::CrossProduct(Up, East));
    Out.MeanDustRatio = MeanDustDepth[0] / SurveyAtmosphere::GetPlanet(0).DustOpticalDepth;
    return Out;
}

void UPlanetEnvironmentSubsystem::BindMeridianSky(ASurveyStar& Star, ASurveyPlanet& Planet)
{
    // A bound star already displays the current phase. Never recapture it as the epoch.
    if (MeridianStar.Get() != &Star || MeridianPlanet.Get() != &Planet)
    {
        MeridianPlanet = &Planet;
        MeridianStar = &Star;
        const FVector Offset = MeridianLocalCm(Star.GetActorLocation());
        StellarDistanceCm = Offset.Size();
        if (StellarDistanceCm > 0.)
        {
            SceneEpochSun = Offset / StellarDistanceCm;
            if (!bUseSavedEpochSun) EpochSun = SceneEpochSun;
        }
    }
    UpdateMeanAerosol();
    UpdateMeridianSky();
}

void UPlanetEnvironmentSubsystem::UpdateMeridianSky()
{
    ASurveyStar* Star = MeridianStar.Get();
    ASurveyPlanet* Planet = MeridianPlanet.Get();
    if (!Star || !Planet || StellarDistanceCm <= 0.) return;
    const FVector BodySun = SurveyWeather::SunAt(0, Clock.Seconds(), EpochSun);
    const FVector WorldSun = Planet->GetActorQuat().RotateVector(BodySun);
    const double Angle = SurveyEnvironment::RotationDegrees(Clock.Seconds(), SurveyAtmosphere::GetPlanet(0).RotationHours);
    const FQuat SkyRotation(Planet->GetActorUpVector(), FMath::DegreesToRadians(-Angle));
    Star->SetApparentPosition(Planet->GetActorLocation() + WorldSun * StellarDistanceCm, WorldSun, SkyRotation);
}

void UPlanetEnvironmentSubsystem::UpdateMeanAerosol()
{
    for (int32 Body = 0; Body < SurveyAtmosphere::PlanetCount; ++Body)
    {
        const auto& Globe = Globes[Body];
        double SumMass = 0.;
        for (int32 I = 0; I < Globe.CellCount(); ++I) SumMass += Globe.Column(I).AirDust;
        MeanDustDepth[Body] = SumMass / Globe.CellCount() * SurveyWeather::DustOpacityM2PerKg;
    }
    if (auto* Planet = MeridianPlanet.Get())
        Planet->ApplyMeanAerosol(MeanDustDepth[0] / SurveyAtmosphere::GetPlanet(0).DustOpticalDepth);
}

bool UPlanetEnvironmentSubsystem::Sample(ESurveyBodyId Body, const FVector& LocalCm, FSurveyEnvironmentSample& Out) const
{
    Out = {};
    const double DistanceCm = LocalCm.Size();
    if (!(DistanceCm > 0.) || !FMath::IsFinite(DistanceCm)) return false;
    const int32 Index = ProfileIndexFor(Body);
    if (Index == INDEX_NONE) return false;

    const auto& Profile = SurveyAtmosphere::GetPlanet(Index);
    const FVector Up = LocalCm / DistanceCm;
    Out.Body = Body;
    Out.LocalCm = LocalCm;
    Out.RadiusKm = Profile.RadiusKm;
    Out.HeightM = DistanceCm * .01 - Profile.RadiusKm * 1000.;
    Out.Seconds = Clock.Seconds();
    Out.WeatherSeconds = Clock.CompletedSteps() * SurveyEnvironment::FClock::StepSeconds;
    Out.SunDirection = SurveyWeather::SunAt(Index, Out.Seconds, EpochSun);
    Out.Solar = SurveyEnvironment::SolarAngles(Up.X, Up.Y, Up.Z,
        Out.SunDirection.X, Out.SunDirection.Y, Out.SunDirection.Z);
    Out.Equilibrium = SurveyAtmosphere::Sample(Profile, Out.HeightM, FMath::Asin(FMath::Clamp(Up.Z, -1., 1.)));
    Out.Weather = Globes[Index].ReadAtAltitude(Up, Out.HeightM);
    Out.AerosolKgM2 = Out.Weather.DustDepth / SurveyWeather::DustOpacityM2PerKg;
    Out.NativeDustScale = NativeDustScale(Index);
    Out.Optics = SurveyAtmosphere::SampleOptics(Profile, Out.HeightM, Out.Weather.DustDepth * Out.NativeDustScale);
    Out.GreenExtinctionPerKm = Out.Optics.GreenExtinctionPerKm();
    Out.PlanetMeanDustDepth = MeanDustDepth[Index];
    if (Out.Weather.DustDepth > Out.PlanetMeanDustDepth)
        Out.RegionalHazeExcessPerM = .001 * Out.Optics.DustExtinction *
            (1. - Out.PlanetMeanDustDepth / Out.Weather.DustDepth);
    if (Out.GreenExtinctionPerKm > 0.) Out.VisibilityKm = -FMath::Loge(.02) / Out.GreenExtinctionPerKm;
    if (Body == ESurveyBodyId::Meridian)
    {
        const double RelativeDust = Out.Weather.DustDepth / Profile.DustOpticalDepth;
        Out.CloudBaseKm = FSurveyCloudForcing::BaseKm;
        Out.CloudTopKm = FSurveyCloudForcing::TopKm;
        Out.CoverageProxy = RelativeDust / (1. + RelativeDust);
        Out.CloudDensityMultiplier = FMath::Min(RelativeDust, 4.);
    }
    return true;
}

double UPlanetEnvironmentSubsystem::NativeDustScale(int32 ProfileIndex) const
{
    if (EnvironmentBodies[ProfileIndex] == ESurveyBodyId::Meridian && MeridianPlanet.IsValid())
        return FMath::Max(0., double(MeridianPlanet->DustOpticalDepth)) / SurveyAtmosphere::GetPlanet(ProfileIndex).DustOpticalDepth;
    return 1.;
}

SurveyAtmosphere::FGreenPathResult UPlanetEnvironmentSubsystem::SampleGreenPath(ESurveyBodyId Body,
    const FVector& StartLocalCm, const FVector& EndLocalCm, int32 Panels) const
{
    const int32 Index = ProfileIndexFor(Body);
    if (Index == INDEX_NONE) return {};
    return SurveyAtmosphere::SampleWeatherGreenPathKm(SurveyAtmosphere::GetPlanet(Index), Globes[Index],
        NativeDustScale(Index), StartLocalCm * 1.e-5, EndLocalCm * 1.e-5, Panels);
}
