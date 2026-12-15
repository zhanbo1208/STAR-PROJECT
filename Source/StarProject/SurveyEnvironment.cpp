#include "SurveyEnvironment.h"
#include "SurveyOrbitSystem.h"
#include "SurveyTerrain.h"
#include "SurveyMode.h"

namespace
{
ESurveyBodyId BodyId(const FString& AtlasId)
{
    if (AtlasId.Equals(TEXT("meridian"), ESearchCase::IgnoreCase)) return ESurveyBodyId::Meridian;
    if (AtlasId.Equals(TEXT("ferrum"), ESearchCase::IgnoreCase)) return ESurveyBodyId::Ferrum;
    if (AtlasId.Equals(TEXT("rime"), ESearchCase::IgnoreCase)) return ESurveyBodyId::Rime;
    if (AtlasId.Equals(TEXT("cinder"), ESearchCase::IgnoreCase)) return ESurveyBodyId::Cinder;
    return ESurveyBodyId::Unknown;
}
}

FSurveyEnvironment FSurveyEnvironment::At(const ASurveyOrbitSystem* Atlas, FVector PointCm,
                                          double SimulationSeconds, bool QueryTerrain)
{
    FSurveyEnvironment Result;
    if (PointCm.ContainsNaN() || !FMath::IsFinite(SimulationSeconds)) return Result;
    Result.Seconds = SimulationSeconds;
    Result.Body = ESurveyBodyId::Meridian;
    Result.ProfileIndex = SurveyAtmosphere::MeridianProfile;
    double RadiusM = SurveyTerrain::MeanRadius * .01;
    if (Atlas)
    {
        const int Index = Atlas->NearestPlanetAt(PointCm, SimulationSeconds);
        if (!Atlas->Orbits().IsValidIndex(Index)) return {};
        const auto& Orbit = Atlas->Orbits()[Index];
        Result.Body = BodyId(Orbit.Id);
        if (Result.Body == ESurveyBodyId::Unknown || Orbit.Profile < 0 ||
            Orbit.Profile >= SurveyAtmosphere::PlanetCount) return {};
        Result.OrbitIndex = Index;
        Result.ProfileIndex = Orbit.Profile;
        Result.Frame = Atlas->PlanetFrame(Index, SimulationSeconds);
        RadiusM = Orbit.RadiusKm * 1000.;
    }
    const FVector Offset = PointCm - Result.Frame.OriginCm;
    const double Distance = Offset.Size();
    Result.Up = Offset.GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector::ZAxisVector);
    Result.LatitudeRad = FMath::Atan2(Result.Up.Z, Result.Up.Size2D());
    Result.DatumM = Distance * .01 - RadiusM;
    const auto& Planet = SurveyAtmosphere::GetPlanet(Result.ProfileIndex);
    Result.Air = SurveyAtmosphere::Sample(Planet, Result.DatumM, Result.LatitudeRad);
    Result.VisibleTopM = SurveyAtmosphere::VisibleTopM(Result.ProfileIndex);
    if (Distance > UE_DOUBLE_SMALL_NUMBER) Result.GravityMS2 = -Result.Up * Result.Air.GravityMS2;
    const FVector East = (FVector::ZAxisVector ^ Result.Up).GetSafeNormal(1.e-20, FVector::YAxisVector);
    Result.WindMS = East * Result.Air.EastWindMS + (Result.Up ^ East) * Result.Air.NorthWindMS;
    if (QueryTerrain)
    {
        Result.TerrainClearanceM = Result.Body == ESurveyBodyId::Meridian
            ? (Distance - SurveyTerrain::GroundRadius(Result.Up)) * .01 : Result.DatumM;
    }
    return Result;
}

double FSurveyEnvironment::SpeedLimitMS(double PressurePa)
{
    // One absolute pressure scale across all worlds. A trace atmosphere gives near-vacuum performance.
    static const double ReferencePa = SurveyAtmosphere::Sample(
        SurveyAtmosphere::GetPlanet(SurveyAtmosphere::MeridianProfile), 0.).PressurePa;
    return FMath::Lerp(1000., 290., FMath::Clamp(PressurePa / ReferencePa, 0., 1.));
}

FSurveyEnvironment ASurveyPawn::EnvironmentAt(FVector PointCm, bool QueryTerrain) const
{
    return FSurveyEnvironment::At(OrbitSystem, PointCm, OrbitSystem ? OrbitSystem->Seconds() : 0., QueryTerrain);
}
