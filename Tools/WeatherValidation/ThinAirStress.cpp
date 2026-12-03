// Manufactured thin-air thermal relaxation and accelerated deterministic replay.
#include "SurveyEnvironmentClock.h"
#include "SurveyWeather.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
using SurveyWeather::FGlobe;
using SurveyEnvironment::FClock;
constexpr double Skin = 220000.;
constexpr double CpN = 29.12/.0280134;
constexpr double Sigma = 5.670374419e-8;
void Require(bool pass,const char* reason) { if (!pass) throw std::runtime_error(reason); }
double Emit(double t) { return Sigma*(t*t)*(t*t); }

void CheckColumn(double x, double dt, double airOffset)
{
    FGlobe globe;
    globe.Initialize(3,6);
    // Invert x = h dt (1/Cground + 1/Cair). No flow or volatile phase change.
    const double airCapacity=1./(x/(2.8*dt)-1./Skin);
    TArray<double> packed;
    globe.Pack(packed);
    for (int i=0;i<globe.CellCount();++i)
    {
        double* c=packed.GetData()+i*FGlobe::ValuesPerColumn;
        c[0]=airCapacity/CpN; c[1]=0.; c[2]=0.; c[3]=0.; c[4]=0.;
        c[5]=250.; c[6]=airCapacity*(c[5]+airOffset);
        c[9]=c[10]=c[11]=0.;
    }
    Require(FGlobe::ValidData(packed,6),"Constructed state unexpectedly rejected");
    globe.Unpack(packed);
    const int i=1;
    const double z=globe.Normal(i).Z;
    const auto& p=SurveyAtmosphere::GetPlanet(3);
    const double rad=.22*Emit(p.SurfaceTemperatureK-p.PoleCoolingK*z*z)-Emit(250.);
    // With the star in the opposite hemisphere and initial winds zero, the first
    // transport increment is exactly zero. Solve separately for total energy and contrast.
    const long double rawDiff=-airOffset;
    const long double exactDiff=rawDiff*std::exp(-x)+(rad/Skin)*dt*(-std::expm1(-x))/x;
    const long double eulerDiff=rawDiff*(1.-x)+rad/Skin*dt;
    const long double initialEnergy=250.L*Skin+(250.L+airOffset)*airCapacity;
    const long double expectedEnergy=initialEnergy+dt*rad;
    globe.Step(dt,-globe.Normal(i));
    const auto& c=globe.Column(i);
    const double observedDiff=c.GroundK-c.AirK();
    const double minDiff=static_cast<double>(std::min(exactDiff,eulerDiff));
    const double maxDiff=static_cast<double>(std::max(exactDiff,eulerDiff));
    if (x>=1.)
        Require(std::abs(observedDiff-exactDiff)<2.e-10,"Stiff thermal contrast disagrees with analytic ODE");
    else if (x<=.5)
        Require(std::abs(observedDiff-eulerDiff)<2.e-10,"Resolved Euler behavior changed");
    else
        Require(observedDiff>=minDiff-2.e-10 && observedDiff<=maxDiff+2.e-10,"Transition outside bounded pair");
    const double balance=static_cast<double>(Skin*c.GroundK+c.AirHeat-expectedEnergy);
    Require(std::abs(balance)<1.e-6 && c.AirK()>0. && std::isfinite(c.AirK()),"Thin-column energy or temperature");
    std::cout<<"column,"<<x<<','<<dt<<','<<airOffset<<','<<airCapacity<<','<<observedDiff<<','<<exactDiff
        <<','<<balance<<'\n';
}

using Fields=std::array<TArray<double>,4>;
struct Simulation
{
    std::array<FGlobe,4> bodies;
    FClock clock;
    FVector epoch=FVector{.1,.2,1.}.GetSafeNormal();
    int rings;
    explicit Simulation(int r,double density) : rings(r)
    {
        for (int b=0;b<4;++b)
        {
            auto& globe=bodies[b]; globe.Initialize(b,r);
            if (density==1.) continue;
            TArray<double> data;
            globe.Pack(data);
            for (int i=0;i<globe.CellCount();++i)
            {
                double* c=data.GetData()+i*FGlobe::ValuesPerColumn;
                for (int k=0;k<5;++k) c[k]*=density;
                c[6]=density*(c[6]+globe.Column(i).HeatCapacity()); // +1 K relative to the soil.
            }
            Require(FGlobe::ValidData(data,rings),"Invalid synthetic starting inventory");
            globe.Unpack(data);
        }
    }
    void Advance(double wall)
    {
        clock.Advance(wall,[this](double dt,double t)
        {
            for (int b=0;b<4;++b) bodies[b].Step(dt,SurveyWeather::SunAt(b,t,epoch));
        });
    }
    Fields Pack() const
    {
        Fields fields;
        for (int b=0;b<4;++b)
        {
            bodies[b].Pack(fields[b]);
            Require(FGlobe::ValidData(fields[b],rings),"Nonphysical temperature, wind or inventory in output");
        }
        return fields;
    }
};
void Write(const Fields& fields,std::ostream& out)
{
    for (const auto& body:fields)
        out.write(reinterpret_cast<const char*>(body.GetData()),body.Num()*sizeof(double));
    Require(bool(out),"Cannot write same-build test stream");
}
void Suite(const std::string& mode,const char* path)
{
    const bool reference=mode=="reference";
    const bool write=mode=="write";
    const int rings=reference?12:6;
    Simulation run(rings,reference?1.:1.e-5);
    const double rate=FClock::MaxRate;
    Require(run.clock.SetRate(rate),"Clock rate");
    if (reference)
    {
        for (int n=0;n<4*240;++n) run.Advance(1./240.);
        Require(run.clock.CompletedSteps()==960,"Default checkpoint step count");
        std::ofstream out(path,std::ios::binary);
        Write(run.Pack(),out);
        return;
    }
    constexpr int count=960; // Four simulated hours with a nearly polar star.
    if (write)
    {
        // One hitch queues the whole clock. Pause for 30 days of wall time with debt outstanding.
        run.Advance(4.);
        Require(run.clock.CompletedSteps()==8 && run.clock.PendingSeconds()==(count-8)*15.,"Lost initial debt");
        auto before=run.Pack();
        Require(run.clock.SetRate(0.),"Cannot pause");
        run.Advance(30.*86400.);
        Require(run.Pack()==before && run.clock.CompletedSteps()==8,"Paused storage changed");
        std::ofstream out(path,std::ios::binary);
        Write(before,out);
        while (run.clock.CompletedSteps()<count)
        {
            Require(run.clock.SetRate(rate),"Cannot resume");
            run.Advance(0.);
        }
        Write(run.Pack(),out);
        return;
    }
    std::ifstream in(path,std::ios::binary);
    auto readFields=[&]
    {
        Fields result;
        for (auto& body:result)
        {
            body.SetNum((2*rings*rings+2)*FGlobe::ValuesPerColumn);
            in.read(reinterpret_cast<char*>(body.GetData()),body.Num()*sizeof(double));
            Require(bool(in) && FGlobe::ValidData(body,rings),"Corrupt test fixture");
        }
        return result;
    };
    const auto resumed=readFields();
    const auto expected=readFields();
    for (int b=0;b<4;++b) run.bodies[b].Unpack(resumed[b]);
    Require(run.clock.Restore(8,(count-8)*15.,rate),"Restore with backlog");
    while (run.clock.CompletedSteps()<count) run.Advance(0.);
    Require(run.Pack()==expected && run.clock.PendingSeconds()==0.,"Fresh process with debt diverged");

    Simulation paced(rings,1.e-5); paced.clock.SetRate(rate);
    for (int n=0;n<count;++n) paced.Advance(1./240.);
    Require(paced.Pack()==expected,"Paced reference differs from restarted four-hour hitch");
    std::cout<<"replay,4 bodies,74 cells,960 steps,1e-5 gas,30 days paused,exact fields\n";
}
}
int main(int argc,char** argv)
{
    std::cout<<std::setprecision(14);
    if (argc==2 && std::string(argv[1])=="columns")
    {
        for (double dt:{7.5,15.,30.})
            for (double x:{.1,.5,.75,1.,2.,200.,1000000.})
                for (double offset:{-1.,1.}) CheckColumn(x,dt,offset);
        return 0;
    }
    if (argc==3)
    {
        std::string mode=argv[1];
        if (mode=="write" || mode=="read" || mode=="reference") { Suite(mode,argv[2]); return 0; }
    }
    return 2;
}
