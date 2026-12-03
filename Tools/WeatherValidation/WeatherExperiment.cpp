#include "SurveyWeather.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace
{
using namespace SurveyWeather;
using Clock=std::chrono::steady_clock;
const FVector InitialSun=FVector(1.,.19,.08).GetSafeNormal();

void Require(bool value, const char* name)
{
    if (!value) throw std::runtime_error(name);
}
double Microseconds(Clock::time_point begin)
{
    return std::chrono::duration<double,std::micro>(Clock::now()-begin).count();
}

double InventoryError(const FInventory& reference, const FInventory& actual)
{
    const auto rel=[](double x,double y) {return std::abs(x-y)/std::max(1.,std::abs(x));};
    return std::max({rel(reference.Nitrogen,actual.Nitrogen),rel(reference.CarbonDioxide,actual.CarbonDioxide),
                     rel(reference.Inert,actual.Inert),rel(reference.Dust,actual.Dust)});
}

void Advance(FGlobe& globe,int body,double time,double dt)
{
    globe.Step(dt,SunAt(body,time+dt/2.,InitialSun));
}

void CheckGeometry(const FGlobe& globe, int body)
{
    const double radius=SurveyAtmosphere::GetPlanet(body).RadiusKm*1000.;
    Require(std::abs(globe.CellCount()*globe.AreaM2()/(4.*UE_DOUBLE_PI*radius*radius)-1.)<1.e-13,"surface area");
    FVector resultant{};
    for (int i=0;i<globe.CellCount();++i)
    {
        const auto& n=globe.Normal(i);
        resultant+=n;
        const auto r=globe.Read(n);
        Require(std::abs(n.Size()-1.)<1.e-14,"unit normal");
        Require(std::abs(r.GroundK-globe.Column(i).GroundK)<1.e-9,"interpolation at site");
        Require(std::abs(n.Dot(r.Wind))<1.e-9,"tangent projection");
    }
    Require(resultant.Size()/globe.CellCount()<1.e-12,"symmetric geometry");
}

void CheckRoundTrip(FGlobe& globe,int body,int rings,double time,double dt)
{
    TArray<double> snapshot;
    globe.Pack(snapshot);
    Require(FGlobe::ValidData(snapshot,rings),"packed weather data rejected");
    FGlobe other;
    other.Initialize(body,rings);
    other.Unpack(snapshot);
    Advance(other,body,time,dt);
    Advance(globe,body,time,dt);
    TArray<double> a,b;
    other.Pack(a);
    globe.Pack(b);
    Require(a==b,"resumed simulation changed");
    snapshot[0]=std::numeric_limits<double>::quiet_NaN();
    Require(!FGlobe::ValidData(snapshot,rings),"nonfinite gas load accepted");
}

struct Range
{
    double low=std::numeric_limits<double>::infinity();
    double high=-std::numeric_limits<double>::infinity();
    void Add(double value)
    {
        Require(std::isfinite(value),"nonfinite state");
        low=std::min(low,value);
        high=std::max(high,value);
    }
};
struct Statistics
{
    Range ground,air,speed,dust;
    double tangentError=0.;
    void Observe(const FGlobe& g)
    {
        for (int i=0;i<g.CellCount();++i)
        {
            const auto& c=g.Column(i);
            ground.Add(c.GroundK);
            air.Add(c.AirK());
            speed.Add(c.Wind.Size());
            dust.Add(c.AirDust);
            Require(c.Nitrogen>=0. && c.CarbonDioxide>=0. && c.Inert>=0. && c.CondensedN>=0.
                && c.CondensedCO2>=0. && c.SurfaceDust>=0. && c.AirDust>=0.,"negative inventory");
            Require(c.GroundK>=20. && c.GroundK<=1000. && c.AirK()>=20. && c.AirK()<=1000.,"temperature outside journal limits");
            tangentError=std::max(tangentError,std::abs(c.Wind.Dot(g.Normal(i))));
        }
    }
};

void LongRun(int body,int rotations,int rings,int dt,const std::string& output)
{
    const auto& p=SurveyAtmosphere::GetPlanet(body);
    const int period=static_cast<int>(p.RotationHours*3600.);
    const int steps=rotations*period/dt;
    Require(steps*dt==rotations*period,"step must divide requested duration");
    FGlobe globe;
    const auto initialBytes=WeatherArrayBytes;
    auto start=Clock::now();
    globe.Initialize(body,rings);
    const double initUs=Microseconds(start);
    const auto globeBytes=sizeof(globe)+WeatherArrayBytes-initialBytes;
    CheckGeometry(globe,body);
    const auto original=globe.Inventory();
    std::ofstream series(output+"/series-"+p.Name+".csv");
    Require(series.good(),"cannot create time series");
    series << std::setprecision(12)
           << "seconds,rotation,substellar_cos_at_fixed_site,site_ground_K,site_air_K,site_wind_m_s,site_dust_optical_depth,relative_inventory_error\n";
    double maxError=0.;
    double advanceUs=0.;
    Statistics stats;
    const int stride=std::max(1,period/(24*dt));
    for(int i=0;i<=steps;++i)
    {
        if(i%stride==0 || i==steps)
        {
            stats.Observe(globe);
            const double err=InventoryError(original,globe.Inventory());
            maxError=std::max(err,maxError);
            const auto site=globe.Read(FVector::XAxisVector);
            series << i*dt << ',' << double(i*dt)/period << ',' << SunAt(body,i*dt,InitialSun).X << ','
                   << site.GroundK << ',' << site.AirK << ',' << site.Wind.Size() << ',' << site.DustDepth << ',' << err << '\n';
        }
        if (i==steps) break;
        start=Clock::now();
        Advance(globe,body,i*dt,dt);
        advanceUs+=Microseconds(start);
    }
    Require(maxError<1.e-10,"closed inventory drift");
    Require(stats.tangentError<1.e-10,"radial momentum");
    CheckRoundTrip(globe,body,rings,steps*dt,dt);

    // Use a repeatable set of directions, both hemispheres and a range of atmospheric heights.
    double checksum=0.;
    start=Clock::now();
    for(int i=0;i<100000;++i)
        checksum+=globe.ReadAtAltitude(globe.Normal((i*37)%globe.CellCount()),(i%500)*100.).PressurePa;
    const double queryUs=Microseconds(start)/100000.;
    Require(checksum>0. && std::isfinite(checksum),"altitude sampling");
    TArray<double> state;
    start=Clock::now();
    for(int i=0;i<1000;++i) {state.Reset(); globe.Pack(state); checksum+=state[5];}
    const double packUs=Microseconds(start)/1000.;
    std::cout << p.Name << ',' << rings << ',' << globe.CellCount() << ',' << dt << ',' << rotations << ',' << steps
              << ',' << stats.ground.low << ',' << stats.ground.high << ',' << stats.air.low << ',' << stats.air.high
              << ',' << stats.speed.high << ',' << stats.dust.low << ',' << stats.dust.high << ',' << maxError << ','
              << stats.tangentError << ',' << initUs << ',' << advanceUs/steps << ',' << queryUs << ',' << packUs
              << ',' << state.Num()*sizeof(double) << ',' << globeBytes << '\n';
}

// One impulse from a uniform thermodynamic state isolates horizontal rotation and drag.
void CheckMomentum(int body,int rings)
{
    FGlobe g;
    g.Initialize(body,rings);
    TArray<double> data;
    g.Pack(data);
    for (int i=0;i<g.CellCount();++i)
    {
        const auto n=g.Normal(i);
        const auto u=8.*FVector::CrossProduct(FVector::ZAxisVector,n);
        const auto offset=i*FGlobe::ValuesPerColumn;
        for (int j=0;j<9;++j) data[offset+j]=data[j];
        data[offset+9]=u.X; data[offset+10]=u.Y; data[offset+11]=u.Z;
    }
    g.Unpack(data);
    constexpr double dt=1.;
    g.Step(dt,InitialSun);
    const double omega=2.*UE_DOUBLE_PI/(3600.*SurveyAtmosphere::GetPlanet(body).RotationHours);
    for (int i=0;i<g.CellCount();++i)
    {
        const auto& n=g.Normal(i);
        const auto initial=8.*FVector::CrossProduct(FVector::ZAxisVector,n);
        const double angle=-2.*omega*n.Z*dt;
        const auto exact=std::exp(-dt/14400.)*(initial*std::cos(angle)+FVector::CrossProduct(n,initial)*std::sin(angle));
        Require((g.Column(i).Wind-exact).Size()<1.e-9,"uniform-pressure inertial oscillation and drag");
    }
}

// Initialize one warmer atmospheric column at fixed mass. Both runs use the
// same moving star. Inspect the propagated anomaly after one rotation.
void InitialSensitivity(int body)
{
    FGlobe control,perturbed;
    control.Initialize(body);
    perturbed.Initialize(body);
    const auto count=control.CellCount();
    const int source=1+FGlobe::Sectors*(FGlobe::Rings/2);
    const auto origin=control.Normal(source);
    TArray<double> snapshot;
    perturbed.Pack(snapshot);
    snapshot[source*FGlobe::ValuesPerColumn+6]+=perturbed.Column(source).HeatCapacity();
    perturbed.Unpack(snapshot);
    Require(std::abs(perturbed.Column(source).AirK()-control.Column(source).AirK()-1.)<1.e-10,
        "initial 1 K anomaly");
    const int period=static_cast<int>(SurveyAtmosphere::GetPlanet(body).RotationHours*3600.);
    for(int t=0;t<period;t+=15)
    {
        Advance(control,body,t,15.);
        Advance(perturbed,body,t,15.);
    }
    double farthest=0.,peak=0.,airRms=0.,windRms=0.;
    for(int i=0;i<count;++i)
    {
        const auto& a=control.Column(i);
        const auto& b=perturbed.Column(i);
        const double d=std::abs(b.AirK()-a.AirK());
        peak=std::max(peak,d);
        airRms+=d*d;
        windRms+=(b.Wind-a.Wind).SizeSquared();
        if(d>.01)
            farthest=std::max(farthest,std::acos(std::clamp(origin.Dot(control.Normal(i)),-1.,1.))*180./UE_DOUBLE_PI);
    }
    Require(InventoryError(control.Inventory(),perturbed.Inventory())<1.e-10,"thermal anomaly changed global inventories");
    Require(std::isfinite(peak) && peak>0. && windRms>0.,"coupled thermal response");
    std::cout << SurveyAtmosphere::GetPlanet(body).Name << ',' << peak << ','
              << std::sqrt(airRms/count) << ',' << std::sqrt(windRms/count) << ',' << farthest << '\n';
}

void Convergence(int body,int rings)
{
    CheckMomentum(body,rings);
    constexpr int duration=7200;
    FGlobe coarse,medium,fine;
    coarse.Initialize(body,rings);
    medium.Initialize(body,rings);
    fine.Initialize(body,rings);
    for(int t=0;t<duration;t+=30)
    {
        Advance(coarse,body,t,30.);
        for(int j=0;j<2;++j) Advance(medium,body,t+j*15.,15.);
        for(int j=0;j<4;++j) Advance(fine,body,t+j*7.5,7.5);
    }
    auto rms=[&](const FGlobe& a,const FGlobe& b)
    {
        std::array<double,3> err{};
        for(int i=0;i<a.CellCount();++i)
        {
            const auto& x=a.Column(i);
            const auto& y=b.Column(i);
            err[0]+=std::pow(x.GroundK-y.GroundK,2);
            err[1]+=(x.Wind-y.Wind).SizeSquared();
            err[2]+=std::pow(x.AirDust-y.AirDust,2);
        }
        for(double& v:err) v=std::sqrt(v/a.CellCount());
        return err;
    };
    const auto e1=rms(coarse,medium),e2=rms(medium,fine);
    std::cout << SurveyAtmosphere::GetPlanet(body).Name << ',' << rings;
    for(int i=0;i<3;++i)
    {
        std::cout << ',' << e1[i] << ',' << e2[i];
        Require(e2[i]<=e1[i]*.9+1.e-16,"timestep refinement");
    }
    std::cout << '\n';
}
}

int main(int argc,char** argv)
{
    try
    {
        std::cout << std::setprecision(12);
        if(argc==3 && std::string(argv[1])=="perturb") InitialSensitivity(std::stoi(argv[2]));
        else if(argc==4 && std::string(argv[1])=="refine") Convergence(std::stoi(argv[2]),std::stoi(argv[3]));
        else if(argc==7 && std::string(argv[1])=="run")
            LongRun(std::stoi(argv[2]),std::stoi(argv[3]),std::stoi(argv[4]),std::stoi(argv[5]),argv[6]);
        else throw std::runtime_error("usage: perturb BODY | refine BODY RINGS | run BODY ROTATIONS RINGS DT OUTPUT_DIR");
    }
    catch(const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
}
