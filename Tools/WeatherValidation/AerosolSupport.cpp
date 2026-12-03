#include "SurveyWeather.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace SurveyWeather;

constexpr double StepSeconds = 15.;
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

// Restore the authored global airborne column by transferring mass between the
// two existing mineral reservoirs. Positive return values are supplemental
// entrainment; negative values are supplemental deposition. The transfer is
// proportional to the donor reservoir, so it remains admissible even after the
// evolving globe has produced a strongly nonuniform dust field.
double RestoreAirborneMean(FGlobe& Globe, double TargetMean)
{
    const long double Count = Globe.CellCount();
    const long double Current = SumAir(Globe);
    const long double Requested = static_cast<long double>(TargetMean) * Count - Current;
    if (std::abs(Requested) < 1.e-20L) return 0.;

    const bool Entrain = Requested > 0.;
    const long double Available = Entrain ? SumSurface(Globe) : Current;
    Require(Available > 0. && std::abs(Requested) <= Available * (1. + 1.e-14L),
        "insufficient donor reservoir");

    TArray<double> State;
    Globe.Pack(State);
    long double Applied = 0.;
    for (int I = 0; I < Globe.CellCount(); ++I)
    {
        const int Base = I * FGlobe::ValuesPerColumn;
        const double Donor = State[Base + (Entrain ? SurfaceDustOffset : AirDustOffset)];
        double Transfer = static_cast<double>(std::abs(Requested) * Donor / Available);
        if (I + 1 == Globe.CellCount())
            Transfer = static_cast<double>(std::abs(Requested) - Applied);
        Applied += Transfer;
        if (Entrain)
        {
            State[Base + AirDustOffset] += Transfer;
            State[Base + SurfaceDustOffset] -= Transfer;
        }
        else
        {
            State[Base + AirDustOffset] -= Transfer;
            State[Base + SurfaceDustOffset] += Transfer;
        }
    }
    Require(FGlobe::ValidData(State), "controller produced invalid weather state");
    Globe.Unpack(State);
    return static_cast<double>(Requested / Count);
}

double Relative(double Reference, double Actual)
{
    return std::abs(Actual - Reference) / std::max(1., std::abs(Reference));
}

void RunBody(int Body, int Rotations)
{
    const auto& Planet = SurveyAtmosphere::GetPlanet(Body);
    const int Period = static_cast<int>(Planet.RotationHours * 3600.);
    const int Steps = Rotations * Period / static_cast<int>(StepSeconds);
    Require(Steps * StepSeconds == Rotations * Period, "step does not divide duration");

    FGlobe Reference, Controlled;
    Reference.Initialize(Body);
    Controlled.Initialize(Body);
    const double Count = Reference.CellCount();
    const double Area = Reference.AreaM2();
    const double PlanetArea = Count * Area;
    const double TargetMean = static_cast<double>(SumAir(Reference) / Count);
    const double InitialSurfaceMean = static_cast<double>(SumSurface(Reference) / Count);
    const auto InitialInventory = Reference.Inventory();

    long double GrossEntrainment = 0.;
    long double GrossDeposition = 0.;
    double MaxStepCorrection = 0.;
    double MaxTargetError = 0.;
    double MaxInventoryError = 0.;
    double MaxWind = 0.;

    for (int I = 0; I < Steps; ++I)
    {
        const double Time = I * StepSeconds;
        const FVector Sun = SunAt(Body, Time + .5 * StepSeconds, InitialSun);
        Reference.Step(StepSeconds, Sun);
        Controlled.Step(StepSeconds, Sun);

        const double Correction = RestoreAirborneMean(Controlled, TargetMean);
        if (Correction >= 0.) GrossEntrainment += Correction;
        else GrossDeposition -= Correction;
        MaxStepCorrection = std::max(MaxStepCorrection, std::abs(Correction));
        MaxTargetError = std::max(MaxTargetError,
            std::abs(static_cast<double>(SumAir(Controlled) / Count) - TargetMean)
                / std::max(1.e-30, TargetMean));
        MaxInventoryError = std::max(MaxInventoryError,
            Relative(InitialInventory.Dust, Controlled.Inventory().Dust));

        for (int Cell = 0; Cell < Reference.CellCount(); ++Cell)
        {
            const auto& A = Reference.Column(Cell);
            const auto& B = Controlled.Column(Cell);
            Require(A.Nitrogen == B.Nitrogen && A.CarbonDioxide == B.CarbonDioxide
                && A.Inert == B.Inert && A.CondensedN == B.CondensedN
                && A.CondensedCO2 == B.CondensedCO2 && A.GroundK == B.GroundK
                && A.AirHeat == B.AirHeat && A.Wind.X == B.Wind.X
                && A.Wind.Y == B.Wind.Y && A.Wind.Z == B.Wind.Z,
                "diagnostic dust transfer changed weather dynamics");
            Require(B.AirDust >= 0. && B.SurfaceDust >= 0., "negative controlled dust");
            MaxWind = std::max(MaxWind, A.Wind.Size());
        }
    }

    const double Duration = Steps * StepSeconds;
    const double ReferenceAir = static_cast<double>(SumAir(Reference) / Count);
    const double ControlledAir = static_cast<double>(SumAir(Controlled) / Count);
    const double ControlledSurface = static_cast<double>(SumSurface(Controlled) / Count);
    const double EntrainmentRate = static_cast<double>(GrossEntrainment) * PlanetArea / Duration;
    const double DepositionRate = static_cast<double>(GrossDeposition) * PlanetArea / Duration;
    const double NetRate = EntrainmentRate - DepositionRate;
    const double ZeroWindSettlingRate = TargetMean * PlanetArea / 172800.;
    Require(MaxTargetError < 5.e-12, "airborne target drift");
    Require(MaxInventoryError < 5.e-12, "controlled dust inventory drift");

    std::cout << std::setprecision(12) << Planet.Name << ',' << Rotations << ',' << Steps << ','
        << TargetMean << ',' << ReferenceAir << ',' << ReferenceAir / TargetMean << ','
        << ControlledAir << ',' << EntrainmentRate << ',' << DepositionRate << ',' << NetRate << ','
        << ZeroWindSettlingRate << ',' << NetRate / ZeroWindSettlingRate << ','
        << static_cast<double>(GrossEntrainment) / InitialSurfaceMean << ','
        << (InitialSurfaceMean - ControlledSurface) / InitialSurfaceMean << ','
        << MaxStepCorrection << ',' << MaxTargetError << ',' << MaxInventoryError << ',' << MaxWind << '\n';
}
}

int main(int Argc, char** Argv)
{
    try
    {
        const int Rotations = Argc > 1 ? std::atoi(Argv[1]) : 1;
        Require(Rotations >= 1 && Rotations <= 100, "rotations must be 1..100");
        std::cout << "body,rotations,steps,initial_air_kg_m2,reference_final_air_kg_m2,"
            "reference_retained_fraction,controlled_final_air_kg_m2,entrainment_global_kg_s,"
            "deposition_global_kg_s,net_support_global_kg_s,zero_wind_settling_global_kg_s,"
            "net_over_zero_wind,gross_entrainment_surface_fraction,final_surface_depletion_fraction,"
            "max_step_mean_correction_kg_m2,max_target_relative_error,max_inventory_relative_error,"
            "max_wind_m_s\n";
        for (int Body = 0; Body < SurveyAtmosphere::PlanetCount; ++Body) RunBody(Body, Rotations);
        return 0;
    }
    catch (const std::exception& Error)
    {
        std::cerr << "Aerosol support experiment failed: " << Error.what() << '\n';
        return 1;
    }
}
