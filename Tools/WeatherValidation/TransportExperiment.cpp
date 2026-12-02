// Prescribe rigid zonal rotation before each step of the production finite-volume solver.
// This isolates its face fluxes from accelerations without duplicating the transport scheme.
#include "SurveyWeather.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

using SurveyWeather::FGlobe;

namespace
{
constexpr double Pi = 3.14159265358979323846;
constexpr double Speed = 60.;  // equatorial m/s
constexpr double Mean = 0.02; // airborne tracer kg/m²
constexpr double Amplitude = 0.01;

double Signal(const FVector& N, double Phase)
{
    // Smooth zonal wave concentrated around the northern polar ring; continuous at the pole.
    const double Envelope = std::exp(-12.*std::pow(N.Z-.84, 2));
    return Mean + Amplitude*Envelope*(N.X*std::cos(Phase) + N.Y*std::sin(Phase));
}

double Run(int Rings, double Dt, bool Uniform)
{
    FGlobe Globe;
    Globe.Initialize(0, Rings, 0., false);
    TArray<double> State;
    Globe.Pack(State);
    const double RadiusM = SurveyAtmosphere::GetPlanet(0).RadiusKm*1000.;
    const double Duration = (Pi/4.)*RadiusM/Speed;
    for (int i=0; i<Globe.CellCount(); ++i)
        State[i*FGlobe::ValuesPerColumn+7] = Uniform ? Mean : Signal(Globe.Normal(i), 0.);
    Globe.Unpack(State);
    double Initial = 0., InitialMin = Mean, InitialMax = Mean;
    for (int i=0; i<Globe.CellCount(); ++i)
    {
        const double Q = Globe.Column(i).AirDust;
        Initial += Q;
        InitialMin = std::min(InitialMin,Q);
        InitialMax = std::max(InitialMax,Q);
    }
    for (double Time=0.; Time<Duration; )
    {
        State.Reset();
        Globe.Pack(State);
        for (int i=0; i<Globe.CellCount(); ++i)
        {
            const FVector W = Speed*FVector::CrossProduct(FVector::ZAxisVector, Globe.Normal(i));
            const int j = i*FGlobe::ValuesPerColumn;
            State[j+9] = W.X; State[j+10] = W.Y; State[j+11] = W.Z;
        }
        Globe.Unpack(State);
        const double Step = std::min(Dt,Duration-Time);
        Globe.Step(Step,FVector::XAxisVector);
        Time += Step;
    }
    double Sum = 0., Error = 0., MaxError = 0.;
    for (int i=0; i<Globe.CellCount(); ++i)
    {
        const double Q = Globe.Column(i).AirDust;
        if (!std::isfinite(Q) || Q < InitialMin-1.e-12 || Q > InitialMax+1.e-12)
            throw std::runtime_error("Tracer violates discrete maximum principle");
        Sum += Q;
        const double Exact = Uniform ? Mean : Signal(Globe.Normal(i),Pi/4.);
        const double Delta = Q-Exact;
        Error += Delta*Delta;
        MaxError = std::max(MaxError,std::abs(Delta));
    }
    const double RelativeDrift = std::abs(Sum-Initial)/Initial;
    if (RelativeDrift>1.e-10 || (Uniform && MaxError>1.e-12))
        throw std::runtime_error("Tracer conservation or constant field preservation failed");
    const double Rms = std::sqrt(Error/Globe.CellCount());
    std::cout << (Uniform?"constant":"zonal_wave") << ',' << Rings << ',' << Dt << ',' << Rms
              << ',' << MaxError << ',' << RelativeDrift << '\n';
    return Rms;
}

void CheckSettling()
{
    FGlobe Globe;
    Globe.Initialize(0);
    TArray<double> State;
    Globe.Pack(State);
    for (int i=0; i<Globe.CellCount(); ++i)
    {
        const int j=i*FGlobe::ValuesPerColumn;
        State[j+9]=State[j+10]=State[j+11]=0.;
    }
    Globe.Unpack(State);
    const double Before=Globe.Column(0).AirDust, Stock=Globe.Column(0).SurfaceDust;
    Globe.Step(15.,FVector::XAxisVector);
    const double Expected=Before*std::exp(-15./172800.);
    if (std::abs(Globe.Column(0).AirDust-Expected)>1.e-14 ||
        std::abs(Globe.Column(0).SurfaceDust-Stock-(Before-Expected))>1.e-14)
        throw std::runtime_error("Settling flux differs from reservoir gain");
}
}

int main()
{
    std::cout << std::setprecision(12) << "experiment,rings,dt_s,rms_kg_m2,max_error_kg_m2,mass_relative_drift\n";
    CheckSettling();
    Run(12,30.,true);
    double Previous=1.;
    for (int Rings : {6,12,24})
    {
        const double Error = Run(Rings,30.,false);
        if (Error >= Previous) throw std::runtime_error("Spatial refinement did not reduce RMS error");
        Previous=Error;
    }
    Run(12,15.,false);
}
