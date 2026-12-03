#pragma once

#include "PlanetEnvironmentSubsystem.h"
#include "SurveyRegionalForcing.h"

struct FSurveyRegionalForcing
{
    ESurveyBodyId Body = ESurveyBodyId::Unknown;
    double HeightM = 0.;
    SurveyRegional::FTile Tile{};
};

// Sample an explicit planet and datum altitude in metres on the game thread.
// Rebuild once after a weather tick or a change to authored optical scaling.
inline bool SampleRegionalForcing(const UPlanetEnvironmentSubsystem& Env, ESurveyBodyId Body,
    const FVector& Centre, const FVector& Across, double HeightM, double HalfWidthDeg, FSurveyRegionalForcing& Out)
{
    int32 Index = INDEX_NONE;
    for (int32 I = 0; I < SurveyAtmosphere::PlanetCount; ++I)
        if (Env.BodyAtProfile(I) == Body) { Index = I; break; }
    if (Index == INDEX_NONE) return false;
    const double RadiusCm = SurveyAtmosphere::GetPlanet(Index).RadiusKm * 1.e5 + HeightM * 100.;
    if (!(RadiusCm > 0.) || !std::isfinite(RadiusCm)) return false;
    FSurveyRegionalForcing Result;
    if (!SurveyRegional::BuildTile(Centre, Across, HalfWidthDeg,
        [&](const FVector& D, SurveyRegional::FSample& Node, double& Time)
        {
            FSurveyEnvironmentSample Point;
            if (!Env.Sample(Body, D * RadiusCm, Point)) return false;
            Time = Point.WeatherSeconds;
            Node = {Point.Weather.Wind, Point.RegionalHazeExcessPerM, Point.AerosolKgM2, Point.Weather.AirK};
            return true;
        }, Result.Tile)) return false;
    Result.Body = Body;
    Result.HeightM = HeightM;
    Out = Result;
    return true;
}
