// Paired perturbation on two independent production globes. Both start with
// identical weather, epoch direction, fixed 15 s steps and authored spin.
#include "SurveyCircularEphemeris.h"
#include "SurveyWeather.h"
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace
{
FVector ToStar(const SurveyEphemeris::FCircularOrbit& Orbit, double T)
{
    SurveyEphemeris::FFrame Frame;
    FVector Sun;
    if (!SurveyEphemeris::Evaluate(Orbit, T, Frame) || !Frame.StellarDirection(FVector::ZeroVector, Sun))
        throw std::runtime_error("invalid fixture geometry");
    return Sun;
}
double MaxInventoryResidual(const SurveyWeather::FInventory& Initial, const SurveyWeather::FInventory& End)
{
    using SurveyWeather::FInventory;
    double Error = 0.;
    for (auto Species : {&FInventory::Nitrogen, &FInventory::CarbonDioxide, &FInventory::Inert, &FInventory::Dust})
    {
        const double Start = Initial.*Species, Final = End.*Species;
        const double Relative = Start > 0. ? std::abs(Final - Start) / Start : std::abs(Final);
        if (!std::isfinite(Relative)) throw std::runtime_error("nonfinite inventory");
        Error = std::max(Error, Relative);
    }
    return Error;
}
}

int main()
{
    std::cout << "planet,season_fraction,cells,steps,spin_h,orbit_days,tilt_deg,"
                 "start_declination_deg,end_stellar_shift_deg,north60_mean_cos_fixed,north60_mean_cos_orbit,"
                 "ground_rms_delta_K,air_rms_delta_K,max_inventory_relative\n" << std::setprecision(17);
    for (int Body = 0; Body < SurveyWeather::GlobeCount; ++Body)
    {
        const auto& Planet = SurveyAtmosphere::GetPlanet(Body);
        const SurveyEphemeris::FCircularOrbit Orbit{9.e7 + 1.7e7 * Body, (180. + 41. * Body) * 86400.,
            Planet.RotationHours * 3600., 12. + 19. * Body, -51. + 47. * Body, 18. - 28. * Body, 16. + 62. * Body};
        for (double Season : {0., .5})
        {
            SurveyWeather::FGlobe Fixed, Moving;
            Fixed.Initialize(Body, 6);
            Moving.Initialize(Body, 6);
            const auto Initial = Fixed.Inventory();
            const double Epoch = Season * Orbit.OrbitPeriodS, Period = Orbit.SiderealPeriodS;
            const int Steps = int(std::lround(Period / 15.));
            if (Steps * 15. != Period) throw std::runtime_error("nonintegral test rotation");
            const FVector EpochSun = ToStar(Orbit, Epoch), North60(.5, 0., std::sqrt(.75));
            double FixedMean = 0., MovingMean = 0.;
            for (int Step = 0; Step < Steps; ++Step)
            {
                const double Midpoint = (Step + .5) * 15.;
                const FVector F = SurveyWeather::SunAt(Body, Midpoint, EpochSun);
                const FVector M = ToStar(Orbit, Epoch + Midpoint);
                Fixed.Step(15., F);
                Moving.Step(15., M);
                FixedMean += std::max(0., F.Dot(North60)) / Steps;
                MovingMean += std::max(0., M.Dot(North60)) / Steps;
            }
            double GroundSquared = 0., AirSquared = 0.;
            for (int I = 0; I < Fixed.CellCount(); ++I)
            {
                const auto& A = Fixed.Column(I);
                const auto& B = Moving.Column(I);
                GroundSquared += std::pow(A.GroundK - B.GroundK, 2) / Fixed.CellCount();
                AirSquared += std::pow(A.AirK() - B.AirK(), 2) / Fixed.CellCount();
            }
            const double Chord = FVector::Dist(SurveyWeather::SunAt(Body, Period, EpochSun), ToStar(Orbit, Epoch + Period));
            const double Angle = 2. * std::asin(std::clamp(.5 * Chord, 0., 1.));
            if (std::abs(Angle - SurveyEphemeris::TwoPi * Period / Orbit.OrbitPeriodS) > 1.e-12)
                throw std::runtime_error("orbital phase increment disagrees with forcing displacement");
            const double Residual = std::max(MaxInventoryResidual(Initial, Moving.Inventory()),
                MaxInventoryResidual(Initial, Fixed.Inventory()));
            if (Residual > 1.e-9 || !std::isfinite(GroundSquared) || !std::isfinite(AirSquared))
                throw std::runtime_error("perturbed weather invariant");
            std::cout << Body << ',' << Season << ',' << Fixed.CellCount() << ',' << Steps << ','
                << Planet.RotationHours << ',' << Orbit.OrbitPeriodS / 86400. << ',' << Orbit.ObliquityDeg << ','
                << std::asin(EpochSun.Z) * (360. / SurveyEphemeris::TwoPi) << ',' << Angle * (360. / SurveyEphemeris::TwoPi)
                << ',' << FixedMean << ',' << MovingMean << ',' << std::sqrt(GroundSquared) << ','
                << std::sqrt(AirSquared) << ',' << Residual << '\n';
        }
    }
}
