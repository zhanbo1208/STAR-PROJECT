// One-step manufactured zonal enthalpy wave, integrated over a fixed half-globe strip.
#include "ThermalStorage.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace
{
using namespace SurveyWeather;
double LatitudeIntegral(double Z)
{
    return .5*(Z*std::sqrt(1.-Z*Z)+std::asin(Z));
}

long double RegionalStorage(const FGlobe& Globe, int Rings, int Body)
{
    long double Sum = 0.;
    for (int Row=0; Row<Rings; ++Row)
        for (int Sector=0; Sector<Rings; ++Sector)
            Sum += WeatherValidation::Storage(Globe.Column(1+2*Rings*Row+Sector), Body);
    return Sum / Globe.CellCount(); // normalized by the entire planet's area
}

double Trial(int Body, int Rings, double Speed)
{
    FGlobe Control, Wave;
    Control.Initialize(Body,Rings);
    Wave.Initialize(Body,Rings);
    const int Cells = Wave.CellCount();
    const double Dz = 4.*Rings/Cells;
    const double Zmax = 1.-2./Cells; // omit both full-longitude polar caps
    const double Width = UE_DOUBLE_PI/Rings;
    const double Phase = UE_DOUBLE_PI/4.; // relative to the first sector's west edge
    const double Dt = std::min(5.,.9*Wave.MaxStepSeconds());
    const double Radius = SurveyAtmosphere::GetPlanet(Body).RadiusKm*1000.;
    const double Shift = Speed*Dt/Radius;

    TArray<double> State;
    Control.Pack(State);
    double Amplitude = .01*Control.Column(0).AirHeat;
    for (int I=0; I<Cells; ++I)
    {
        Amplitude = std::min(Amplitude,.01*Control.Column(I).AirHeat);
        const auto Wind = Speed*FVector::CrossProduct(FVector::ZAxisVector,Control.Normal(I));
        const int Base = I*FGlobe::ValuesPerColumn;
        State[Base+9]=Wind.X;
        State[Base+10]=Wind.Y;
        State[Base+11]=Wind.Z;
    }
    Control.Unpack(State);
    for (int Row=0; Row<Rings; ++Row)
    {
        const double Bottom = -Zmax+Row*Dz;
        const double MeanCosLat = (LatitudeIntegral(Bottom+Dz)-LatitudeIntegral(Bottom))/Dz;
        for (int Sector=0; Sector<2*Rings; ++Sector)
        {
            const double West = Sector*Width-Phase;
            const double MeanCosLon = (std::sin(West+Width)-std::sin(West))/Width;
            const int Cell = 1+2*Rings*Row+Sector;
            State[Cell*FGlobe::ValuesPerColumn+6] += Amplitude*MeanCosLat*MeanCosLon;
        }
    }
    Wave.Unpack(State);
    const auto Difference = [&]{return RegionalStorage(Wave,Rings,Body)-RegionalStorage(Control,Rings,Body);};
    const auto Initial = Difference();
    Control.Step(Dt,FVector::XAxisVector);
    Wave.Step(Dt,FVector::XAxisVector);
    const long double Observed = (Difference()-Initial)/Dt;
    // Integrate the translated cosine over longitude [0,pi] and z in [-Zmax,Zmax].
    const double Expected = Amplitude*LatitudeIntegral(Zmax)*2.*std::cos(Phase+.5*Shift)
        *std::sin(.5*Shift)/(UE_DOUBLE_PI*Dt);
    const double Error = std::abs(Observed/Expected-1.);
    if (!std::isfinite(Error) || Observed*Expected<=0.) throw std::runtime_error("Regional heat direction");
    std::printf("%d,%d,%.0f,%.9g,%.10Lg,%.10g,%.9g\n",Body,Rings,Speed,Dt,Observed,Expected,Error);
    return Error;
}
}

int main()
{
    std::puts("body,rings,equatorial_wind_m_s,dt_s,observed_W_m2,analytic_W_m2,relative_error");
    for (int Body=0; Body<SurveyWeather::GlobeCount; ++Body)
        for (double Speed : {-60.,60.})
        {
            double Previous = 1.;
            for (int Rings : {6,12,24,48})
            {
                const double Error = Trial(Body,Rings,Speed);
                if (Error>.72*Previous || (Rings==48 && Error>.04))
                    throw std::runtime_error("Regional heat convergence");
                Previous = Error;
            }
        }
}
