#include "SurveyRegionalForcing.h"
#include "SurveyWeather.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
using namespace SurveyRegional;
using Clock = std::chrono::steady_clock;
void Require(bool Ok) { if (!Ok) throw std::runtime_error("regional tile validation failed"); }

double Percentile(std::vector<double> V, double P)
{
    std::sort(V.begin(), V.end());
    return V[std::size_t(std::ceil(P * V.size())) - 1];
}

void ConstantAndInvalid()
{
    auto Constant = [](const FVector&, FSample& S, double& T)
    {
        S = {FVector::ZeroVector, .002, .6, 220.};
        T = 150.;
        return true;
    };
    FTile T;
    Require(BuildTile(FVector::ZAxisVector, FVector::YAxisVector, 10., Constant, T));
    FSample S;
    Require(T.Read(T.Up + T.HalfSlope * (T.Across + T.Along), S) && std::abs(S.AirK - 220.) < 1.e-12);
    Require(!T.Read(-T.Up, S) && !T.Read(T.Up + 1.01 * T.HalfSlope * T.Across, S));
    Require(!T.Read(FVector::ZeroVector, S) && !T.Read(FVector(NAN, 0., 1.), S));
    Require(!BuildTile(T.Up, T.Up, 4., Constant, T) && !BuildTile(T.Up, T.Across, 0., Constant, T));
    int N = 0;
    auto Mixed = [&](const FVector& D, FSample& Node, double& Time)
    { Constant(D, Node, Time); Time += ++N > 10 ? 15. : 0.; return true; };
    auto Corrupt = [&](const FVector& D, FSample& Node, double& Time)
    { Constant(D, Node, Time); Node.HazeExcessPerM = -.01; return true; };
    Require(!BuildTile(T.Up, T.Across, 4., Mixed, T) && !BuildTile(T.Up, T.Across, 4., Corrupt, T));
    Require(T.WeatherSeconds == 150. && T.Nodes[0].HazeExcessPerM == .002);
}
}

int main()
{
    ConstantAndInvalid();
    std::cout << "planet,site,half_width_deg,values,bytes,holdout_points,max_wind_error_ms,max_tangent_ms,"
                 "max_air_error_K,max_dust_error_kgm2,max_excess_error_per_m,build_p50_us,build_p95_us,"
                 "read_p50_ns,read_p95_ns,direct_p50_ns,direct_p95_ns\n" << std::setprecision(12);
    for (int B = 0; B < SurveyWeather::GlobeCount; ++B)
    {
        SurveyWeather::FGlobe Globe;
        Globe.Initialize(B);
        const auto& P = SurveyAtmosphere::GetPlanet(B);
        for (int Step = 0; Step < 120; ++Step)
            Globe.Step(15., SurveyWeather::SunAt(B, (Step + .5) * 15., FVector::XAxisVector));
        double MeanDepth = 0.;
        for (int I = 0; I < Globe.CellCount(); ++I)
            MeanDepth += Globe.Column(I).AirDust * SurveyWeather::DustOpacityM2PerKg / Globe.CellCount();
        auto Direct = [&](const FVector& D, FSample& S, double& T)
        {
            constexpr double HeightM = 5000.;
            const auto R = Globe.ReadAtAltitude(D, HeightM);
            const auto Optics = SurveyAtmosphere::SampleOptics(P, HeightM, R.DustDepth);
            const double Excess = R.DustDepth > MeanDepth
                ? .001 * Optics.DustExtinction * (1. - MeanDepth / R.DustDepth) : 0.;
            S = {R.Wind, Excess, R.DustDepth / SurveyWeather::DustOpacityM2PerKg, R.AirK};
            T = 1800.;
            return true;
        };
        for (int Site = 0; Site < 3; ++Site)
        {
            const FVector U = Site == 0 ? FVector(-1., 0., 0.) : Site == 1 ? FVector::ZAxisVector :
                FVector(-.8, .12, -.58).GetSafeNormal();
            const FVector Hint = Site == 1 ? FVector::YAxisVector : SurveyWeather::EastAt(U);
            for (double Half : {3., 15.})
            {
                FTile Tile;
                std::vector<double> Builds, Reads, DirectTimes;
                for (int Run = 0; Run < 31; ++Run)
                {
                    const auto Start = Clock::now();
                    Require(BuildTile(U, Hint, Half, Direct, Tile));
                    Builds.push_back(std::chrono::duration<double, std::micro>(Clock::now() - Start).count());
                }
                std::array<FVector, 100> Directions;
                double Wind = 0., Air = 0., Dust = 0., Haze = 0., Radial = 0.;
                for (int K = 0; K < 100; ++K)
                {
                    const double X = -1. + (2. * (K % 10) + .5) / 10.;
                    const double Y = -1. + (2. * (K / 10) + .7) / 10.;
                    FVector D = (U + Tile.HalfSlope * (X * Tile.Across + Y * Tile.Along)).GetSafeNormal();
                    Directions[K] = D;
                    FSample Actual, Approx;
                    double T = 0.;
                    Require(Direct(D, Actual, T) && Tile.Read(D, Approx));
                    Wind = std::max(Wind, FVector::Dist(Actual.WindBodyMS, Approx.WindBodyMS));
                    Radial = std::max(Radial, std::abs(Approx.WindBodyMS.Dot(D)));
                    Air = std::max(Air, std::abs(Approx.AirK - Actual.AirK));
                    Dust = std::max(Dust, std::abs(Approx.DustKgM2 - Actual.DustKgM2));
                    Haze = std::max(Haze, std::abs(Approx.HazeExcessPerM - Actual.HazeExcessPerM));
                    Require(Approx.HazeExcessPerM >= 0. && Approx.DustKgM2 >= 0.);
                }
                // Accumulate both paths' outputs to keep queries observable to the optimizer.
                double Checksum = 0.;
                for (int Run = 0; Run < 31; ++Run)
                {
                    FSample S;
                    const auto Start = Clock::now();
                    for (const auto& D : Directions) { Require(Tile.Read(D, S)); Checksum += S.AirK; }
                    const auto Mid = Clock::now();
                    double T = 0.;
                    for (const auto& D : Directions) { Require(Direct(D, S, T)); Checksum += S.AirK; }
                    const auto End = Clock::now();
                    Reads.push_back(std::chrono::duration<double, std::nano>(Mid-Start).count() / Directions.size());
                    DirectTimes.push_back(std::chrono::duration<double, std::nano>(End-Mid).count() / Directions.size());
                }
                Require(Checksum > 0. && Radial < 1.e-11);
                std::cout << B << ',' << (Site == 0 ? "antimeridian" : Site == 1 ? "north_pole" : "midlatitude")
                    << ',' << Half << ',' << Tile.Nodes.size() << ',' << sizeof(Tile) << ',' << Directions.size()
                    << ',' << Wind << ',' << Radial << ',' << Air << ',' << Dust << ',' << Haze
                    << ',' << Percentile(Builds, .5) << ',' << Percentile(Builds, .95)
                    << ',' << Percentile(Reads, .5) << ',' << Percentile(Reads, .95)
                    << ',' << Percentile(DirectTimes, .5) << ',' << Percentile(DirectTimes, .95) << '\n';
            }
        }
    }
}
