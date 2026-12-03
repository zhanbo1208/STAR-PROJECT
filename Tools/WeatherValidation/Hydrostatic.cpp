// Independent identities for the production hydrostatic and optical model.
#include "SurveyAtmosphereModel.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void Require(bool ok, const char* check)
{
    if (!ok) { std::fprintf(stderr,"FAIL %s\n",check); std::exit(1); }
}
int main()
{
    using namespace SurveyAtmosphere;
    constexpr double datumKPa[] = {29.89, 7.95, 15.94, .0895};
    for (int body=0; body<PlanetCount; ++body)
    {
        const auto& p=GetPlanet(body);
        const auto g=p.Gas;
        const double molarMass=.0280134*g.Nitrogen+.0319988*g.Oxygen+.0440095*g.CarbonDioxide+.039948*g.Argon;
        const double specificR=8.314462618/molarMass;
        const double cp=(29.12*g.Nitrogen+29.38*g.Oxygen+37.13*g.CarbonDioxide+20.79*g.Argon)/molarMass;
        const double radius=p.RadiusKm*1000.;
        const double theoreticalG=6.67430e-11*(4.*std::acos(-1.)/3.)*p.BulkDensityKgM3*radius;
        const auto base=Sample(p,0.);
        Require(std::abs(base.GravityMS2/theoreticalG-1.)<1.e-13,"datum gravity");
        Require(std::abs(base.PressurePa/1000./datumKPa[body]-1.)<.001,"datum pressure");
        double maxResidual=0.;
        for (const double lat : {-1.57,-.6,0.,.6,1.57})
        {
            const auto datum=Sample(p,0.,lat);
            const double lidPhi=.22*datum.TemperatureK/(.65*theoreticalG/cp);
            const double lid=lidPhi*radius/(radius-lidPhi);
            const auto below=Sample(p,lid-.01,lat),above=Sample(p,lid+.01,lat);
            Require(std::abs(above.PressurePa/below.PressurePa-1.)<2.e-5,"pressure continuous across lid");
            Require(std::abs(above.TemperatureK-below.TemperatureK)<.0005,"temperature continuous across lid");
            for (double altitude : {-1000.,0.,3000.,10000.,lid,1.2*lid,2.*lid})
            {
                const auto a=Sample(p,altitude,lat);
                const double dP=(Sample(p,altitude+.5,lat).PressurePa-Sample(p,altitude-.5,lat).PressurePa);
                maxResidual=std::max(maxResidual,std::abs(dP/(a.DensityKgM3*a.GravityMS2)+1.));
                Require(std::abs(a.PressurePa/(a.DensityKgM3*specificR*a.TemperatureK)-1.)<1.e-12,"ideal gas identity");
            }
            const auto space=Sample(p,2.e7,lat);
            Require(space.TemperatureK==0. && space.PressurePa==0. && space.DensityKgM3==0. && space.GravityMS2>0.,"vacuum cutoff");
        }
        Require(maxResidual<1.e-5,"hydrostatic derivative");
        const auto optical=SampleOptics(p,0.,p.DustOpticalDepth);
        const auto vacuum=SampleOptics(p,2.e7,p.DustOpticalDepth);
        Require(optical.Green>optical.Red && optical.Blue>optical.Green,"Rayleigh ordering");
        const double t5=optical.GreenTransmission(5.);
        Require(t5>0. && t5<1. && std::abs(optical.GreenTransmission(10.)-t5*t5)<1.e-14,"Beer-Lambert composition");
        Require(vacuum.GreenTransmission(123.)==1.,"optical cutoff");
        Require(std::abs(LockerPressurePa(75000.,base.PressurePa,6.,true)-(base.PressurePa+(75000.-base.PressurePa)/std::exp(1.)))<1.e-9,"sample locker e-folding");
        std::printf("%s %.9g %.9g %.5g\n",p.Name,base.PressurePa,maxResidual,t5);
    }
}
