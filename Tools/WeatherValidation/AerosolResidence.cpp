#include "SurveyWeather.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace SurveyWeather;

constexpr double StepSeconds = 15.;
constexpr double SecondsPerDay = 86400.;
constexpr int AirDustOffset = 7;
constexpr int SurfaceDustOffset = 8;
const FVector InitialSun = FVector(1., .19, .08).GetSafeNormal();

void Require(bool Value, const char* Message)
{
    if (!Value) throw std::runtime_error(Message);
}

long double SumAir(const FGlobe& Globe)
{
    long double Result = 0.;
    for (int I = 0; I < Globe.CellCount(); ++I) Result += Globe.Column(I).AirDust;
    return Result;
}

long double SumSurface(const FGlobe& Globe)
{
    long double Result = 0.;
    for (int I = 0; I < Globe.CellCount(); ++I) Result += Globe.Column(I).SurfaceDust;
    return Result;
}

std::vector<int> FarthestPointOrder(const FGlobe& Globe)
{
    const int Count = Globe.CellCount();
    std::vector<int> Order;
    std::vector<bool> Selected(Count, false);
    std::vector<double> NearestDot(Count, -1.);
    int Next = 0;
    double Best = -std::numeric_limits<double>::infinity();
    for (int I = 0; I < Count; ++I)
    {
        const double Score = Globe.Normal(I).Dot(FVector::XAxisVector);
        if (Score > Best) { Best = Score; Next = I; }
    }
    while (static_cast<int>(Order.size()) < Count)
    {
        Selected[Next] = true;
        Order.push_back(Next);
        for (int I = 0; I < Count; ++I)
            if (!Selected[I]) NearestDot[I] = std::max(NearestDot[I], Globe.Normal(I).Dot(Globe.Normal(Next)));
        double Farthest = std::numeric_limits<double>::infinity();
        int Candidate = -1;
        for (int I = 0; I < Count; ++I)
            if (!Selected[I] && NearestDot[I] < Farthest)
            {
                Farthest = NearestDot[I];
                Candidate = I;
            }
        Next = Candidate;
    }
    return Order;
}

void Settle(FGlobe& Globe, double ResidenceSeconds)
{
    const double Fraction = -std::expm1(-StepSeconds / ResidenceSeconds);
    TArray<double> State;
    Globe.Pack(State);
    for (int I = 0; I < Globe.CellCount(); ++I)
    {
        const int Base = I * FGlobe::ValuesPerColumn;
        const double Total = State[Base + AirDustOffset] + State[Base + SurfaceDustOffset];
        State[Base + AirDustOffset] *= 1. - Fraction;
        State[Base + SurfaceDustOffset] = Total - State[Base + AirDustOffset];
    }
    Require(FGlobe::ValidData(State), "custom settling produced invalid state");
    Globe.Unpack(State);
}

double ApplySupport(FGlobe& Globe, const std::vector<bool>& Active, long double Requested)
{
    long double Available = 0.;
    for (int I = 0; I < Globe.CellCount(); ++I)
        if (Active[I]) Available += Globe.Column(I).SurfaceDust;
    const long double Target = std::min(std::max(0.L, Requested), Available);
    if (Target <= 0.) return 0.;

    TArray<double> State;
    Globe.Pack(State);
    long double Applied = 0.;
    int Last = -1;
    for (int I = 0; I < Globe.CellCount(); ++I) if (Active[I]) Last = I;
    for (int I = 0; I < Globe.CellCount(); ++I)
    {
        if (!Active[I]) continue;
        const int Base = I * FGlobe::ValuesPerColumn;
        double Transfer = I == Last
            ? static_cast<double>(Target - Applied)
            : static_cast<double>(Target * State[Base + SurfaceDustOffset] / Available);
        Transfer = std::clamp(Transfer, 0., State[Base + SurfaceDustOffset]);
        Applied += Transfer;
        const double Total = State[Base + AirDustOffset] + State[Base + SurfaceDustOffset];
        State[Base + AirDustOffset] += Transfer;
        State[Base + SurfaceDustOffset] = Total - State[Base + AirDustOffset];
    }
    Require(FGlobe::ValidData(State), "residence source produced invalid state");
    Globe.Unpack(State);
    return static_cast<double>(Applied);
}

void RunCase(int Body, int Rotations, double ResidenceDays)
{
    const auto& Planet = SurveyAtmosphere::GetPlanet(Body);
    const int Period = static_cast<int>(Planet.RotationHours * 3600.);
    const int Steps = Rotations * Period / static_cast<int>(StepSeconds);
    Require(Steps * StepSeconds == Rotations * Period, "step does not divide duration");

    FGlobe Globe;
    // Retain production advection/diffusion/weather and replace only the mineral
    // phase exchange with the exact settling law under test.
    Globe.Initialize(Body, FGlobe::Rings, 800., false);
    const int CellCount = Globe.CellCount();
    const int ActiveCount = CellCount / 2;
    const auto Order = FarthestPointOrder(Globe);
    std::vector<bool> Active(CellCount, false);
    for (int I = 0; I < ActiveCount; ++I) Active[Order[I]] = true;

    const double TargetMean = static_cast<double>(SumAir(Globe) / CellCount);
    const double InitialSurfaceMean = static_cast<double>(SumSurface(Globe) / CellCount);
    const double InitialDust = Globe.Inventory().Dust;
    const double ResidenceSeconds = ResidenceDays * SecondsPerDay;
    const double IdealPerStep = TargetMean * (-std::expm1(-StepSeconds / ResidenceSeconds));
    const double DefaultPerStep = TargetMean * (-std::expm1(-StepSeconds / (2. * SecondsPerDay)));
    const double IdealCumulative = IdealPerStep * Steps;
    long double AppliedColumnSum = 0.;
    double FirstShortfallRotation = -1.;
    double MaxWind = 0.;
    double MaxInventoryError = 0.;

    for (int Step = 0; Step < Steps; ++Step)
    {
        const double Time = Step * StepSeconds;
        Globe.Step(StepSeconds, SunAt(Body, Time + .5 * StepSeconds, InitialSun));
        Settle(Globe, ResidenceSeconds);
        const long double Requested = static_cast<long double>(TargetMean) * CellCount - SumAir(Globe);
        Require(Requested >= -1.e-15L, "test world developed net natural lifting");
        const double Applied = ApplySupport(Globe, Active, Requested);
        AppliedColumnSum += Applied;
        if (FirstShortfallRotation < 0. && Applied + 1.e-18 < Requested)
            FirstShortfallRotation = static_cast<double>((Step + 1) * StepSeconds) / Period;
        MaxInventoryError = std::max(MaxInventoryError,
            std::abs(Globe.Inventory().Dust - InitialDust) / InitialDust);
        for (int I = 0; I < CellCount; ++I) MaxWind = std::max(MaxWind, Globe.Column(I).Wind.Size());
    }

    const double FinalMean = static_cast<double>(SumAir(Globe) / CellCount);
    double Rms = 0., Minimum = std::numeric_limits<double>::infinity(), Maximum = 0.;
    long double ActiveSurface = 0.;
    for (int I = 0; I < CellCount; ++I)
    {
        const double Ratio = Globe.Column(I).AirDust / TargetMean;
        Rms += (Ratio - 1.) * (Ratio - 1.) / CellCount;
        Minimum = std::min(Minimum, Ratio);
        Maximum = std::max(Maximum, Ratio);
        if (Active[I]) ActiveSurface += Globe.Column(I).SurfaceDust;
    }
    const double Duration = Steps * StepSeconds;
    const double InitialActiveSurface = InitialSurfaceMean * ActiveCount;
    Require(MaxWind < 6., "residence experiment requires a no-lift world");
    Require(MaxInventoryError < 5.e-12, "residence dust inventory drift");

    std::cout << std::setprecision(12) << Planet.Name << ',' << Rotations << ',' << Steps << ','
        << ResidenceDays << ',' << Duration / SecondsPerDay << ',' << Duration / ResidenceSeconds << ','
        << std::exp(-Duration / ResidenceSeconds) << ',' << IdealPerStep / DefaultPerStep << ','
        << static_cast<double>(AppliedColumnSum / CellCount) / IdealCumulative << ','
        << FirstShortfallRotation << ',' << FinalMean / TargetMean << ',' << std::sqrt(Rms) << ','
        << Minimum << ',' << Maximum << ',' << static_cast<double>(ActiveSurface) / InitialActiveSurface << ','
        << MaxInventoryError << ',' << MaxWind << '\n';
}
}

int main(int Argc, char** Argv)
{
    try
    {
        const int Rotations = Argc > 1 ? std::atoi(Argv[1]) : 1;
        Require(Rotations >= 1 && Rotations <= 100, "rotations must be 1..100");
        const bool LongLived = Argc > 2 && std::string(Argv[2]) == "long";
        Require(Argc <= 2 || LongLived, "optional mode must be long");
        std::cout << "body,rotations,steps,residence_days,duration_days,duration_to_residence,"
            "unforced_survival_fraction,support_rate_to_two_day,applied_fraction_of_ideal,"
            "first_shortfall_rotation,final_global_air_fraction,final_spatial_rms_fraction,"
            "min_local_air_fraction,max_local_air_fraction,active_surface_remaining_fraction,"
            "max_inventory_relative_error,max_wind_m_s\n";
        constexpr double ResidenceDays[] = {2., 7., 30., 100., 365.};
        constexpr double LongResidenceDays[] = {1000., 3650.};
        for (int Body = 0; Body < 3; ++Body)
            if (LongLived)
                for (double Days : LongResidenceDays) RunCase(Body, Rotations, Days);
            else
                for (double Days : ResidenceDays) RunCase(Body, Rotations, Days);
        return 0;
    }
    catch (const std::exception& Error)
    {
        std::cerr << "Aerosol residence experiment failed: " << Error.what() << '\n';
        return 1;
    }
}
