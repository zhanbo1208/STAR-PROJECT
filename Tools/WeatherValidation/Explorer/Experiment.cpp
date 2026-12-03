#include "SurveyCircularEphemeris.h"
#include "SurveyEnvironmentClock.h"
#include "SurveyExplorerObservation.h"
#include <array>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
void Require(bool Condition, const char* Message)
{
    if (!Condition) throw std::runtime_error(Message);
}
void VectorFields(FVector V) { std::cout << ',' << V.X << ',' << V.Y << ',' << V.Z; }

void Geometry()
{
    using namespace SurveyEphemeris;
    std::cout << "planet,radius_km,orbit_s,spin_s,tilt_deg,node_deg,orbit0_deg,spin0_deg,t_s,"
                 "cx_km,cy_km,cz_km,vx_kms,vy_kms,vz_kms,polex,poley,polez,sunx,suny,sunz,"
                 "sitex,sitey,sitez,px_km,py_km,pz_km\n";
    for (int Body = 0; Body < SurveyAtmosphere::PlanetCount; ++Body)
    {
        const auto& Profile = SurveyAtmosphere::GetPlanet(Body);
        const FCircularOrbit Orbit{9.e7 + 1.7e7 * Body, (180. + 41. * Body) * 86400.,
            Profile.RotationHours * 3600., 12. + 19. * Body, -51. + 47. * Body, 18. - 28. * Body, 16. + 62. * Body};
        const FVector Site = FVector(0.3, -0.4, std::sqrt(.75)) * Profile.RadiusKm;
        for (double T : {0., -12345.5, .25 * Orbit.OrbitPeriodS, .5 * Orbit.OrbitPeriodS,
            3. * Orbit.OrbitPeriodS, SurveyEnvironment::FClock::MaxSeconds - 1.25})
        {
            FFrame Frame;
            FVector Sun, SiteSun;
            Require(Evaluate(Orbit, T, Frame), "valid orbit rejected");
            Require(Frame.StellarDirection(FVector::ZeroVector, Sun) && Frame.StellarDirection(Site, SiteSun), "sun");
            Require(FVector::Dist(Frame.ToBodyVector(Frame.ToInertialVector(Site)), Site) < 1.e-10, "frame inverse");
            Require(FVector::Dist(FVector::CrossProduct(Frame.X, Frame.Y), Frame.Z) < 1.e-14, "handedness");
            std::cout << Body << ',' << Orbit.RadiusKm << ',' << Orbit.OrbitPeriodS << ',' << Orbit.SiderealPeriodS
                << ',' << Orbit.ObliquityDeg << ',' << Orbit.PoleLongitudeDeg << ',' << Orbit.OrbitPhaseDeg
                << ',' << Orbit.SpinPhaseDeg << ',' << T;
            VectorFields(Frame.CenterKm); VectorFields(Frame.CenterVelocityKmS); VectorFields(Frame.Z);
            VectorFields(Sun); VectorFields(SiteSun); VectorFields(Site);
            std::cout << '\n';
        }
    }
    // Independent limiting cases, including locked and retrograde polar orientations.
    FFrame Frame;
    for (double Tilt : {0., 180.})
    {
        const FCircularOrbit O{1.e8, 600000., 30000., Tilt, 0., 0., 0.};
        const double Sign = Tilt == 0. ? 1. : -1.;
        const double Solar = 1. / std::abs(Sign / O.SiderealPeriodS - 1. / O.OrbitPeriodS);
        FVector Start, Again;
        Require(Evaluate(O, 0., Frame) && Frame.StellarDirection(FVector::ZeroVector, Start), "epoch");
        Require(Evaluate(O, Solar, Frame) && Frame.StellarDirection(FVector::ZeroVector, Again)
            && FVector::Dist(Start, Again) < 1.e-13, "solar vs sidereal");
    }
    FCircularOrbit Locked{1.e8, 90000., 90000., 0., 0., 0., 0.};
    FVector S;
    Require(Evaluate(Locked, 0., Frame) && !Frame.StellarDirection(FVector(-1.e8, 0., 0.), S), "star point");
    Require(Evaluate(Locked, 3512345., Frame) && Frame.StellarDirection(FVector::ZeroVector, S)
        && FVector::Dist(S, -FVector::XAxisVector) < 1.e-13, "synchronous orbit");
    Locked.OrbitPeriodS = 0.;
    auto Previous = Frame.CenterKm;
    Require(!Evaluate(Locked, 0., Frame) && FVector::Dist(Frame.CenterKm, Previous) == 0., "bad period mutation");
    Locked.OrbitPeriodS = 90000.;
    Require(!Evaluate(Locked, std::numeric_limits<double>::infinity(), Frame), "bad time");
}
void LegScenarios()
{
    using namespace SurveyAtmosphere;
    using namespace SurveyExplorer;
    std::cout << "planet,weather_s,scenario,distance_km,path_status,tau550,transmission,"
                 "bearing,tailwind_ms,rightwind_ms,target_pressure_pa,target_temperature_k\n";
    for (int Body = 0; Body < SurveyWeather::GlobeCount; ++Body)
    {
        const auto& P = GetPlanet(Body);
        SurveyWeather::FGlobe Globe;
        Globe.Initialize(Body);
        const FVector Sun = FVector(1., .19, .08).GetSafeNormal();
        const FVector A = FVector::XAxisVector * (P.RadiusKm * 1.e5);
        const FVector B = A + FVector::YAxisVector * 1.e6;
        const std::array<const char*,4> Names{"prospect_10km", "ascent_20km", "below_datum", "vacuum_10km"};
        for (double T : {0., 1800.})
        {
            if (T > 0.)
                for (double S = 0.; S < T; S += 15.) Globe.Step(15., SurveyWeather::SunAt(Body, S + 7.5, Sun));
            auto Point = [&](const FVector& Cm, SurveyWeather::FReading& R, double& Time)
            {
                R = Globe.ReadAtAltitude(Cm.GetSafeNormal(), (Cm.Size() * 1.e-5 - P.RadiusKm) * 1000.);
                Time = T;
                return true;
            };
            auto Path = [&](const FVector& Start, const FVector& End)
            {
                return SampleWeatherGreenPathKm(P, Globe, 1., Start * 1.e-5, End * 1.e-5, 32);
            };
            const std::array<FVector,4> Start{A, A, A, A * 10.};
            const std::array<FVector,4> End{B, A + FVector::XAxisVector * 2.e6, -A, A * 10. + FVector::YAxisVector * 1.e6};
            for (int I = 0; I < 4; ++I)
            {
                FLegObservation Report, Reverse;
                Require(ObserveLeg(Start[I], End[I], Point, Path, Report), "observation");
                Require(ObserveLeg(End[I], Start[I], Point, Path, Reverse), "reverse observation");
                Require(Report.SightLine.Status == Reverse.SightLine.Status
                    && std::abs(Report.SightLine.GreenOpticalDepth - Reverse.SightLine.GreenOpticalDepth) < 1.e-9,
                    "path reciprocity");
                Require((I == 2) == (Report.SightLine.Status == EGreenPathStatus::BelowDatum), "body occultation");
                Require(Report.HasBearing == (I == 0 || I == 3), "wrong tangent bearing");
                if (I == 0)
                    Require(std::abs(Report.TailwindMS - Report.ObserverWeather.Wind.Y) < 1.e-11
                        && std::abs(Report.RightWindMS + Report.ObserverWeather.Wind.Z) < 1.e-11, "wind axes");
                if (I == 1)
                {
                    const auto Optics = SampleOptics(P, 0., Globe.Read(FVector::XAxisVector).DustDepth);
                    const double Tau = -Optics.Green * Optics.GasHeightKm * std::expm1(-20. / Optics.GasHeightKm)
                        - (Optics.GreenExtinctionPerKm() - Optics.Green) * Optics.DustHeightKm * std::expm1(-20. / Optics.DustHeightKm);
                    Require(std::abs(Tau - Report.SightLine.GreenOpticalDepth) < 1.e-5, "analytic radial extinction");
                }
                if (I == 3) Require(Report.SightLine.Transmission == 1. && Report.TargetWeather.PressurePa == 0., "vacuum");
                std::cout << Body << ',' << T << ',' << Names[I] << ',' << Report.LengthKm << ','
                    << (I == 2 ? "below_datum" : "integrated") << ',';
                if (I != 2) std::cout << Report.SightLine.GreenOpticalDepth;
                std::cout << ',';
                if (I != 2) std::cout << Report.SightLine.Transmission;
                std::cout << ',' << Report.HasBearing << ',';
                if (Report.HasBearing) std::cout << Report.TailwindMS;
                std::cout << ',';
                if (Report.HasBearing) std::cout << Report.RightWindMS;
                std::cout << ',' << Report.TargetWeather.PressurePa << ',' << Report.TargetWeather.AirK << '\n';
            }
            FLegObservation Sentinel;
            Sentinel.LengthKm = 123.;
            int Reads = 0;
            auto Mismatch = [&](const FVector&, SurveyWeather::FReading&, double& Time)
            { Time = double(++Reads); return true; };
            Require(!ObserveLeg(A, B, Mismatch, Path, Sentinel) && Sentinel.LengthKm == 123., "mixed-time mutation");
            Require(!ObserveLeg(FVector::ZeroVector, B, Point, Path, Sentinel), "invalid observer");
        }
    }
}
}

int main(int argc, char** argv)
{
    std::cout << std::setprecision(17);
    if (argc != 2) return 2;
    if (std::string_view(argv[1]) == "frames") Geometry();
    else if (std::string_view(argv[1]) == "legs") LegScenarios();
    else return 2;
}
