#pragma once

#include "CoreMinimal.h"
#include <algorithm>
#include <cmath>

// Apply to PR #10's FAtmosphereVisualState. Authored is an unmodified copy of the
// preset. Use one planet-wide field for its global deck and per-site samples for fog.
struct FSurveyCloudForcing
{
    FVector DriftKm = FVector::ZeroVector;
    double Seconds = 0., EastMS = 0., NorthMS = 0., MeanDustRatio = 1.;
    static constexpr double BaseKm = 3., TopKm = 7.;
    static FVector AnchorUp() { return FVector{.89, .42, -.17}.GetSafeNormal(); }
    template<class TVisualState>
    void Apply(const TVisualState& Authored, TVisualState& State, FVector& WindKm, double& EvolutionPhase) const
    {
        const double Ratio = std::clamp(MeanDustRatio, 0., 4.);
        State.CloudCoverage = std::clamp(double(Authored.CloudCoverage) * 2. * Ratio / (1. + Ratio), 0., 1.);
        State.CloudExtinctionPerM = std::clamp(double(Authored.CloudExtinctionPerM) * Ratio, 0., .05);
        State.CloudBaseKm = BaseKm;
        State.CloudTopKm = TopKm;
        State.CloudWindEastNorthMS.X = EastMS;
        State.CloudWindEastNorthMS.Y = NorthMS;
        WindKm = DriftKm; // PR #10 Apply() negates this physical displacement for texture lookup.
        EvolutionPhase = std::fmod(Seconds * (double(Authored.EvolutionPerHour) / 3600.), 4096.);
    }
};
