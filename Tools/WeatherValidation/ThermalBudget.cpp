// Independent heat ledger for the default finite-volume weather step.
// Equal-area cell means are energies per square metre of total planetary area.
#include "SurveyWeather.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

using namespace SurveyWeather;
namespace
{
constexpr long double SkinCapacity[] = {320000, 170000, 290000, 220000};
constexpr long double Sigma = 5.670374419e-8L;

long double Radiation(long double K)
{
    return Sigma*K*K*K*K;
}

long double Storage(const FColumn& C, int Body)
{
    // Zero latent energy is assigned to gas. Condensation releases latent heat.
    const long double N = C.CondensedN/.0280134L;
    const long double CO2 = C.CondensedCO2/.0440095L;
    return C.AirHeat + (SkinCapacity[Body]+29.12L*N+37.13L*CO2)*C.GroundK
        - 5600.L*N - 25900.L*CO2;
}

void Audit(int Body)
{
    FGlobe Globe;
    Globe.Initialize(Body);
    const auto& P = SurveyAtmosphere::GetPlanet(Body);
    const auto Cells = Globe.CellCount();
    const double End = P.RotationHours*3600.;
    const long double Flux = 3.12L*Radiation(P.SurfaceTemperatureK-P.PoleCoolingK/3.L);
    const FVector InitialSun = FVector{1.,.19,.08}.GetSafeNormal();
    std::vector<long double> Down(Cells);
    long double Initial = 0.;
    for (int I=0; I<Cells; ++I)
    {
        Down[I] = .22L*Radiation(Globe.Column(I).GroundK);
        Initial += Storage(Globe.Column(I),Body);
    }

    long double Solar=0., Infrared=0., Emitted=0., PeakResidual=0., Current=Initial;
    if (Globe.MaxStepSeconds()<15.) throw std::runtime_error("Ledger needs substep sampling");
    for (double T=0.; T<End;)
    {
        const double Dt = std::min(15.,End-T);
        const auto Sun = SunAt(Body,T+.5*Dt,InitialSun);
        long double AbsorbedStep=0., DownStep=0., EmittedStep=0.;
        for (int I=0; I<Cells; ++I)
        {
            AbsorbedStep += Dt*Flux*std::max(0.,Globe.Normal(I).Dot(Sun));
            DownStep += Dt*Down[I];
            EmittedStep += Dt*Radiation(Globe.Column(I).GroundK);
        }
        Globe.Step(Dt,Sun);
        const long double Previous = Current;
        Current = 0.;
        for (int I=0; I<Cells; ++I) Current += Storage(Globe.Column(I),Body);
        const long double Error = Current-Previous-(AbsorbedStep+DownStep-EmittedStep);
        if (!std::isfinite(Error)) throw std::runtime_error("Nonfinite thermal budget");
        PeakResidual = std::max(PeakResidual,std::abs(Error)/Cells);
        Solar += AbsorbedStep;
        Infrared += DownStep;
        Emitted += EmittedStep;
        T += Dt;
    }
    const long double Net = Current-Initial;
    const long double Residual = Net-(Solar+Infrared-Emitted);
    if (PeakResidual>1.e-5L || std::abs(Residual)>1.e-9L*(Solar+Infrared+Emitted))
        throw std::runtime_error("Thermal budget closure");
    std::printf("%d,%.0f,%.9Lg,%.9Lg,%.9Lg,%.9Lg,%.9Lg,%.9Lg\n",
        Body,End,Solar/Cells,Infrared/Cells,Emitted/Cells,Net/Cells,Residual/Cells,PeakResidual);
}
}
int main()
{
    std::puts("body,seconds,solar_J_m2,down_IR_J_m2,emitted_J_m2,stored_change_J_m2,residual_J_m2,max_step_abs_residual_J_m2");
    for (int Body=0; Body<GlobeCount; ++Body) Audit(Body);
}
