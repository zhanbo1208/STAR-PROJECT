#pragma once

#include "PlanetEnvironmentSubsystem.h"
#include "SurveyExplorerObservation.h"

// Both endpoints belong to Body. For points supplied by Meridian gameplay,
// call Environment.MeridianLocalCm first. No actor, physics, or journal mutation.
inline bool ObserveSurveyLeg(const UPlanetEnvironmentSubsystem& Environment, ESurveyBodyId Body,
    const FVector& ObserverCm, const FVector& TargetCm, SurveyExplorer::FLegObservation& Out)
{
    return SurveyExplorer::ObserveLeg(ObserverCm, TargetCm,
        [&](const FVector& P, SurveyWeather::FReading& Reading, double& WeatherSeconds)
        {
            FSurveyEnvironmentSample Sample;
            if (!Environment.Sample(Body, P, Sample)) return false;
            Reading = Sample.Weather;
            WeatherSeconds = Sample.WeatherSeconds;
            return true;
        },
        [&](const FVector& A, const FVector& B) { return Environment.SampleGreenPath(Body, A, B); }, Out);
}
