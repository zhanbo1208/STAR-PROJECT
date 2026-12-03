// Manufactured solutions for the production transport, pressure and momentum operators.
#include "SurveyWeather.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace
{
using namespace SurveyWeather;
void Require(bool Condition, const char* Message)
{
    if (!Condition) throw std::runtime_error(Message);
}

void CheckWeatherColumn(int Body)
{
    FGlobe Globe;
    Globe.Initialize(Body);
    TArray<double> State;
    Globe.Pack(State);
    for (int Cell = 0; Cell < Globe.CellCount(); ++Cell)
        State[FGlobe::ValuesPerColumn * Cell + 6] *= 1.15; // Perturb air heat at fixed mass.
    Globe.Unpack(State);

    double MaxResidual = 0.;
    for (double Altitude : {-1000., 100., 3000., 10000., 60000.})
    {
        const auto At = Globe.ReadAtAltitude(FVector::XAxisVector, Altitude);
        const auto Low = Globe.ReadAtAltitude(FVector::XAxisVector, Altitude - .5);
        const auto High = Globe.ReadAtAltitude(FVector::XAxisVector, Altitude + .5);
        const double Ratio = (High.PressurePa - Low.PressurePa) / (-At.DensityKgM3 * At.GravityMS2);
        MaxResidual = std::max(MaxResidual, std::abs(Ratio - 1.));
    }
    std::printf("Body %d warmed hydrostatic maximum relative residual %.9g\n", Body, MaxResidual);
    Require(MaxResidual < 2.e-8, "Warmed column pressure gradient");
}

void CheckPolarMomentum()
{
    FGlobe Globe;
    Globe.Initialize(0);
    TArray<double> State;
    Globe.Pack(State);
    // Uniform pressure potential gives zero initial forcing. Seed a tangent impulse
    // at each pole to isolate the momentum update during the first integration step.
    for (int Cell = 0; Cell < Globe.CellCount(); ++Cell)
    {
        const int Offset = FGlobe::ValuesPerColumn * Cell;
        for (int Field = 0; Field < 9; ++Field) State[Offset + Field] = State[Field];
        for (int Field = 9; Field < 12; ++Field) State[Offset + Field] = 0.;
    }
    State[9] = 10.;
    State[State.Num() - 3] = 10.;
    Globe.Unpack(State);
    constexpr double Dt = 15.;
    Globe.Step(Dt, FVector::XAxisVector);
    for (int Cell : {0, Globe.CellCount()-1})
    {
        const double Z = Globe.Normal(Cell).Z;
        const double F = Z * 4. * UE_DOUBLE_PI / (SurveyAtmosphere::GetPlanet(0).RotationHours * 3600.);
        const double Speed = 10. * std::exp(-Dt / 14400.);
        const FVector Exact{Speed * std::cos(F * Dt), -Z * Speed * std::sin(F * Dt), 0.};
        const double Error = (Globe.Column(Cell).Wind - Exact).Size();
        std::printf("Polar momentum %d analytical error %.9g m/s\n", Cell, Error);
        Require(Error < 1.e-6, "Polar impulse direction and decay");
    }
}

void CheckPolarTracer()
{
    FGlobe Globe;
    Globe.Initialize(0, 48, 1.e6, false);
    TArray<double> State;
    Globe.Pack(State);
    for (int Cell = 0; Cell < Globe.CellCount(); ++Cell)
    {
        const int Base = FGlobe::ValuesPerColumn * Cell;
        const FVector Wind = 95. * EastAt(Globe.Normal(Cell));
        State[Base + 7] = Cell == 0 ? 1. : 0.; // One kg/m² at the south cap.
        State[Base + 8] = 0.;
        State[Base + 9] = Wind.X;
        State[Base + 10] = Wind.Y;
        State[Base + 11] = Wind.Z;
    }
    Globe.Unpack(State);
    const double InitialMass = Globe.Inventory().Dust;
    for (int Step = 0; Step < 200; ++Step) Globe.Step(30., FVector::XAxisVector);

    double Minimum = 1.;
    for (int Cell = 0; Cell < Globe.CellCount(); ++Cell)
        Minimum = std::min(Minimum, Globe.Column(Cell).AirDust);
    const double Residual = Globe.Inventory().Dust / InitialMass - 1.;
    std::printf("%d-cell polar plume after 6000 s: minimum %.9g kg/m2, relative residual %.9g\n",
        Globe.CellCount(), Minimum, Residual);
    Require(Minimum >= 0. && std::abs(Residual) < 1.e-11, "Polar positivity and conservation");
}
}

int main()
{
    for (int Body = 0; Body < SurveyWeather::GlobeCount; ++Body) CheckWeatherColumn(Body);
    CheckPolarMomentum();
    CheckPolarTracer();
}
