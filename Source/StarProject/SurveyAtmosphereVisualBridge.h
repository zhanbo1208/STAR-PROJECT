#pragma once

// Include this header from PR #10's AtmosphereVisuals.cpp when integrating that branch.
// Its FAtmosphereVisualState is intentionally outside the root game's build inputs.
#if __has_include("AtmosphereVisuals.h")
#include "AtmosphereVisuals.h"
#include "PlanetEnvironmentSubsystem.h"

inline void ApplyEnvironmentToMeridianClouds(
    const UPlanetEnvironmentSubsystem& Environment,
    const FAtmosphereVisualState& AuthoredPreset,
    FAtmosphereVisualState& State,
    FVector3d& WindKm,
    double& EvolutionPhase)
{
    Environment.MeridianCloudForcing().Apply(AuthoredPreset, State, WindKm, EvolutionPhase);
}
#endif
