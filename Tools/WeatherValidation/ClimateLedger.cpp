// Independent energy and transport audit of individual production FGlobe substeps.
#include "ClimateGridFaces.h"
#include "ThermalStorage.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
using SurveyWeather::FColumn;
using SurveyWeather::FGlobe;
constexpr double Sigma = 5.670374419e-8;
constexpr double CpN = 29.12/.0280134, CpC = 37.13/.0440095, CpA = 20.79/.039948;
constexpr double LatentN = 5600./.0280134, LatentC = 25900./.0440095;
constexpr std::array<double, 4> Skin = {320000.,170000.,290000.,220000.};
constexpr std::array<const char*, 4> Bodies = {"Meridian","Ferrum","Rime","Cinder"};
constexpr std::array<const char*, 3> Regions = {"global","night","high_latitude"};

double Emit(double k) { return Sigma*(k*k)*(k*k); }
struct State
{
    double ground, air, latent;
};
State Observe(const FColumn& c, int body)
{
    return {(Skin[body]+CpN*c.CondensedN+CpC*c.CondensedCO2)*c.GroundK, c.AirHeat,
        LatentN*c.CondensedN+LatentC*c.CondensedCO2};
}
struct Budget
{
    double cells=0., solar=0., down=0., emitted=0., sensible=0.;
    double ground=0., air=0., latent=0., phaseSensible=0.;
    double heatIn=0., heatOut=0., capacityIn=0., capacityOut=0., massIn=0., massOut=0.;
    double sweptHeat=0., sweptMass=0.;
};
struct Local
{
    State before;
    double solar, emitted, sensible, heatChange, capacityChange;
    std::array<int,3> mask;
};
struct Climate
{
    double ground=0., air=0., wind=0., aerosol=0., tropics=0., polar=0., siteMin=1.e10,siteMax=0.;
    double phaseCos=0.,phaseSin=0.;
};

void Adjust(FGlobe& globe, int rings, const std::string& config)
{
    TArray<double> initial;
    globe.Pack(initial);
    for (int i=0; i<globe.CellCount(); ++i)
    {
        double* cell=initial.GetData()+FGlobe::ValuesPerColumn*i;
        double air=globe.Column(i).AirK();
        if (config=="warm") { cell[5]+=3.; air+=3.; }
        if (config=="light")
            for (int j=0; j<3; ++j) cell[j]*=.75;
        if (config=="argon")
        {
            cell[2]+=.2*(cell[0]+cell[1]);
            cell[0]*=.8; cell[1]*=.8;
        }
        if (config=="frost")
        {
            cell[1]+=.12*cell[0]; cell[0]*=.88;
        }
        cell[6]=air*(CpN*cell[0]+CpC*cell[1]+CpA*cell[2]);
    }
    if (!FGlobe::ValidData(initial,rings))
        throw std::runtime_error("Invalid synthetic initial state");
    globe.Unpack(initial);
}

double CheckInventory(const SurveyWeather::FInventory& before, const SurveyWeather::FInventory& now)
{
    const auto relative=[](double a,double b){return std::abs(a-b)/std::max(1.,std::abs(a));};
    return std::max({relative(before.Nitrogen,now.Nitrogen),relative(before.CarbonDioxide,now.CarbonDioxide),
        relative(before.Inert,now.Inert),relative(before.Dust,now.Dust)});
}

void Run(int body, int rings, int rotations, const std::string& config)
{
    FGlobe globe;
    globe.Initialize(body,rings);
    if (config=="warm" || config=="light" || config=="argon" || config=="frost") Adjust(globe,rings,config);
    const auto inventory=globe.Inventory();
    const auto& p=SurveyAtmosphere::GetPlanet(body);
    const double period=p.RotationHours*3600.;
    const auto faces=WeatherValidation::GridFaces(globe,rings,p.RadiusKm*1000.);
    const auto sun0=(config=="tilted" ? FVector{1.,.19,1.} : FVector{1.,.19,.08}).GetSafeNormal();
    const double solarSpeed=config=="fast_sun" ? 2. : 1.;
    const double dtMax=config=="dt30" ? 30. : 15.;
    const double flux=3.12*Emit(p.SurfaceTemperatureK-p.PoleCoolingK/3.);
    const int n=globe.CellCount();
    std::vector<Local> local(n);
    std::vector<double> down(n);
    int tropics=0, polar=0;
    for (int i=0;i<n;++i)
    {
        const double z=globe.Normal(i).Z;
        down[i]=.22*Emit(p.SurfaceTemperatureK-p.PoleCoolingK*z*z);
        tropics+=std::abs(z)<=.5; polar+=std::abs(z)>=std::sqrt(.5);
    }

    for (int rotation=1; rotation<=rotations; ++rotation)
    {
        const double end=rotation*period;
        std::array<Budget,3> budgets{};
        Climate climate;
        const auto startSun=SurveyWeather::SunAt(body,solarSpeed*(end-period),sun0);
        std::vector<int> previousNight(n);
        double initialNightHeat=0.,initialNightMass=0.;
        for (int i=0;i<n;++i)
        {
            previousNight[i]=globe.Normal(i).Dot(startSun)<=0.;
            const auto& c=globe.Column(i);
            initialNightHeat+=previousNight[i]*WeatherValidation::Storage(c,body);
            initialNightMass+=previousNight[i]*(c.Gas()+c.CondensedN+c.CondensedCO2);
        }
        double peakStepResidual=0.;
        for (double t=end-period; t<end;)
        {
            const double dt=std::min({dtMax,globe.MaxStepSeconds(),end-t});
            const auto sun=SurveyWeather::SunAt(body,solarSpeed*(t+.5*dt),sun0);
            for (int i=0;i<n;++i)
            {
                const double mu=globe.Normal(i).Dot(sun);
                const auto& c=globe.Column(i);
                local[i]={Observe(c,body),flux*std::max(0.,mu),Emit(c.GroundK),0.,0.,0.,
                    {1,mu<=0.,std::abs(globe.Normal(i).Z)>=std::sqrt(.5)}};
                const int changed=local[i].mask[1]-previousNight[i];
                if (changed)
                {
                    budgets[1].sweptHeat+=changed*WeatherValidation::Storage(c,body);
                    budgets[1].sweptMass+=changed*(c.Gas()+c.CondensedN+c.CondensedCO2);
                }
                previousNight[i]=local[i].mask[1];
            }
            // Reconstruct the pre-sensible temperature from signed heat and mixture-capacity advection.
            for (const auto& f:faces)
            {
                const auto& a=globe.Column(f.A);
                const auto& b=globe.Column(f.B);
                const double u=.5*(a.Wind+b.Wind).Dot(f.Normal);
                const auto& donor=u>=0. ? a:b;
                const double swept=u*f.LengthPerArea*dt;
                const double h=swept*donor.AirHeat, cap=swept*donor.HeatCapacity();
                local[f.A].heatChange-=h; local[f.B].heatChange+=h;
                local[f.A].capacityChange-=cap; local[f.B].capacityChange+=cap;
                for (int r=1;r<3;++r)
                {
                    const int sign=local[f.B].mask[r]-local[f.A].mask[r];
                    if (!sign) continue;
                    auto& budget=budgets[r];
                    const double heat=sign*h, capacity=sign*cap, mass=sign*swept*donor.Gas();
                    budget.heatIn+=std::max(0.,heat); budget.heatOut+=std::max(0.,-heat);
                    budget.capacityIn+=std::max(0.,capacity); budget.capacityOut+=std::max(0.,-capacity);
                    budget.massIn+=std::max(0.,mass); budget.massOut+=std::max(0.,-mass);
                }
            }
            for (int i=0;i<n;++i)
            {
                const auto& c=globe.Column(i);
                auto& l=local[i];
                const double mixedK=(c.AirHeat+l.heatChange)/(c.HeatCapacity()+l.capacityChange);
                l.sensible=dt*2.8*(c.GroundK-mixedK);
            }
            const double oldSite=globe.Read(FVector::XAxisVector).GroundK;
            globe.Step(dt,sun);
            double stepResidual=0.;
            for (int i=0;i<n;++i)
            {
                const auto& l=local[i];
                const auto& c=globe.Column(i);
                const State after=Observe(c,body);
                const double ground=after.ground-l.before.ground, air=after.air-l.before.air;
                const double latent=after.latent-l.before.latent;
                // Conditional enthalpy carried by matter changing phase, inferred from the air inventory.
                const double phaseSensible=l.heatChange+l.sensible-air;
                const double radiative=dt*(l.solar+down[i]-l.emitted);
                const double error=ground+air-latent-l.heatChange-radiative;
                if (!std::isfinite(error) || !std::isfinite(c.Wind.SizeSquared()) ||
                    c.AirDust<0. || c.SurfaceDust<0. || c.Gas()<=0. || c.GroundK<=0. || c.AirK()<=0.)
                    throw std::runtime_error("Invalid state in audited cell");
                stepResidual=std::max(stepResidual,std::abs(error)/dt);
                for (int r=0;r<3;++r)
                {
                    if (!l.mask[r]) continue;
                    auto& b=budgets[r];
                    b.cells+=dt; b.solar+=dt*l.solar; b.down+=dt*down[i]; b.emitted+=dt*l.emitted;
                    b.sensible+=l.sensible; b.ground+=ground; b.air+=air; b.latent+=latent;
                    b.phaseSensible+=phaseSensible;
                }
                climate.ground+=dt*c.GroundK;
                climate.air+=dt*c.AirK(); climate.wind+=dt*c.Wind.SizeSquared();
                climate.aerosol+=dt*c.AirDust;
                if (std::abs(globe.Normal(i).Z)<=.5) climate.tropics+=dt*c.GroundK;
                if (l.mask[2]) climate.polar+=dt*c.GroundK;
            }
            peakStepResidual=std::max(peakStepResidual,stepResidual);
            const double site=globe.Read(FVector::XAxisVector).GroundK;
            climate.siteMin=std::min({climate.siteMin,oldSite,site}); climate.siteMax=std::max({climate.siteMax,oldSite,site});
            const double harmonic=dt*(.5*(oldSite+site)-p.SurfaceTemperatureK)/std::hypot(sun.X,sun.Y);
            climate.phaseCos+=harmonic*sun.X; climate.phaseSin-=harmonic*sun.Y;
            t+=dt;
        }
        const auto endSun=SurveyWeather::SunAt(body,solarSpeed*end,sun0);
        double finalNightHeat=0.,finalNightMass=0.;
        for (int i=0;i<n;++i)
        {
            const int night=globe.Normal(i).Dot(endSun)<=0.;
            const auto& c=globe.Column(i);
            const double energy=WeatherValidation::Storage(c,body);
            const double mass=c.Gas()+c.CondensedN+c.CondensedCO2;
            finalNightHeat+=night*energy;
            finalNightMass+=night*mass;
            budgets[1].sweptHeat+=(night-previousNight[i])*energy;
            budgets[1].sweptMass+=(night-previousNight[i])*mass;
        }
        const double scale=n*period;
        const auto& night=budgets[1];
        const double materialMass=night.massIn-night.massOut;
        const double heatClosure=finalNightHeat-initialNightHeat-night.sweptHeat
            -(night.ground+night.air-night.latent);
        const double massClosure=finalNightMass-initialNightMass-night.sweptMass-materialMass;
        if (std::abs(heatClosure)>scale*1.e-6 || std::abs(massClosure)>1.e-10*initialNightMass)
            throw std::runtime_error("Moving night-region endpoint balance failed");
        const double drift=CheckInventory(inventory,globe.Inventory());
        if (drift>1.e-9 || peakStepResidual>2.e-5) throw std::runtime_error("Per-cell energy or global inventory failure");
        for (int r=0;r<3;++r)
        {
            const auto& b=budgets[r];
            const double transport=b.heatIn-b.heatOut, capacity=b.capacityIn-b.capacityOut;
            const double mismatch=(b.ground+b.air-b.latent)-(b.solar+b.down-b.emitted+transport);
            const double norm=b.solar+b.down+b.emitted+b.heatIn+b.heatOut;
            if (!std::isfinite(mismatch) || std::abs(mismatch)>1.e-9*norm)
                throw std::runtime_error("Region energy closure failure");
            std::cout<<"ledger,"<<Bodies[body]<<','<<config<<','<<rings<<','<<rotation<<','<<Regions[r]<<','<<b.cells/scale;
            for (double v:{b.solar,b.down,b.emitted,b.sensible,b.ground,b.air,b.latent,b.phaseSensible,
                transport,capacity,b.massIn-b.massOut,b.heatIn,b.heatOut,b.capacityIn,b.capacityOut,
                transport-p.SurfaceTemperatureK*capacity,b.sweptHeat,b.sweptMass,mismatch})
                std::cout<<','<<v/scale;
            std::cout<<','<<std::abs(mismatch)/norm<<'\n';
        }
        const double lag=std::atan2(climate.phaseSin,climate.phaseCos)*period/(solarSpeed*2.*UE_DOUBLE_PI*3600.);
        std::cout<<"climate,"<<Bodies[body]<<','<<config<<','<<rings<<','<<rotation<<','<<climate.ground/scale
            <<','<<climate.air/scale<<','<<std::sqrt(climate.wind/scale)<<','<<climate.aerosol/scale
            <<','<<(climate.tropics/tropics-climate.polar/polar)/period<<','<<climate.siteMax-climate.siteMin
            <<','<<2.*std::hypot(climate.phaseCos,climate.phaseSin)/period<<','<<lag
            <<','<<drift<<','<<peakStepResidual<<'\n';
    }
}
}
int main(int argc,char** argv)
{
    if (argc!=5) throw std::runtime_error("Expected body-index rings rotations configuration");
    const int body=std::stoi(argv[1]), rings=std::stoi(argv[2]), rotations=std::stoi(argv[3]);
    const std::string config=argv[4];
    const std::array<std::string,8> configs={"reference","warm","light","argon","frost","tilted","dt30","fast_sun"};
    if (body<0 || body>=4 || rings<4 || rings>48 || rotations<1 || rotations>128 ||
        std::find(configs.begin(),configs.end(),config)==configs.end() || (config=="frost" && body!=2))
        throw std::runtime_error("Unsupported climate experiment");
    std::cout<<std::setprecision(13);
    Run(body,rings,rotations,config);
}
