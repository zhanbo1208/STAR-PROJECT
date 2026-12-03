// Run from the project root with the standalone headers used by run.py.
#include "SurveyCloudForcing.h"
#include <cassert>
#include <iostream>

struct FVisualFixture
{
    float CloudCoverage = .5f, CloudExtinctionPerM = .0055f;
    float CloudBaseKm = 0.f, CloudTopKm = 0.f, EvolutionPerHour = .6f;
    struct { double X = 0., Y = 0.; } CloudWindEastNorthMS;
};

int main()
{
    const FVisualFixture Authored;
    FVisualFixture State;
    FSurveyCloudForcing Input;
    Input.EastMS = 3.; Input.NorthMS = -2.; Input.MeanDustRatio = 2.;
    Input.DriftKm = {1.,2.,3.}; Input.Seconds = 7200.;
    FVector Drift;
    double Phase = -1.;
    for (int I = 0; I < 3; ++I) Input.Apply(Authored,State,Drift,Phase);
    assert(std::abs(State.CloudCoverage - 2./3.) < 1.e-6);
    assert(State.CloudExtinctionPerM == 2.f*Authored.CloudExtinctionPerM);
    assert(Drift.X == 1. && Drift.Y == 2. && Drift.Z == 3.);
    assert(std::abs(Phase - 1.2) < 1.e-6);
    assert(State.CloudBaseKm == 3.f && State.CloudTopKm == 7.f);
    assert(State.CloudWindEastNorthMS.X == 3. && State.CloudWindEastNorthMS.Y == -2.);
    Input.MeanDustRatio = 0.;
    Input.Apply(Authored,State,Drift,Phase);
    assert(State.CloudCoverage == 0.f && State.CloudExtinctionPerM == 0.f);
    std::cout << "PASS: anchor wind, signed displacement, absolute phase, authored scaling and replay.\n";
}
