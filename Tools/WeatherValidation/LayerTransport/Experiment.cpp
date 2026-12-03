#include "Exchange.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

namespace
{
using namespace LayerTransport;
using SurveyWeather::FGlobe;
constexpr double Fraction=.3;
constexpr double Dt=15.;

void Check(bool condition,const char* message){if(!condition) throw std::runtime_error(message);}
std::array<double,4> Totals(const Mobile& q)
{
    return {q[CL]+q[CU],q[HL]+q[HU],q[FineL]+q[FineU],q[CoarseL]+q[CoarseU]};
}
std::array<double,4> Global(const State& columns)
{
    std::array<double,4> sum{};
    for(const auto& c:columns)
    {
        const auto local=Totals(c.q);
        for(int m=0;m<4;++m) sum[m]+=local[m];
    }
    return sum;
}
enum class EFlow { Still, Polar, Evolving };

void ExactFace()
{
    constexpr int rings=12, sectors=24;
    FGlobe parent;parent.Initialize(0,rings);
    const int n=parent.CellCount(),target=1+(rings/2)*sectors, west=target+sectors-1;
    State state(n);
    std::vector<FVector> winds(n);
    for(int i=0;i<n;++i)
    {
        const double c=i==west?4.e5:1.e5,t=i==west?270.:300.;
        state[i].q={.3*c,.7*c,.3*c*t,.7*c*t,.002,.001,.004,.001};
        winds[i]=60.*FVector::CrossProduct(FVector::ZAxisVector,parent.Normal(i));
    }
    const double z=parent.Normal(target).Z,dz=sectors*2./n;
    const double line=1000.*SurveyAtmosphere::GetPlanet(0).RadiusKm*(std::asin(z+.5*dz)-std::asin(z-.5*dz));
    const double cfl=Dt*60.*std::sqrt(1.-z*z)*std::cos(UE_DOUBLE_PI/sectors)*line/parent.AreaM2();
    Transport transport(parent,0,rings);
    transport.Advance(state,winds,Dt);
    const double expected=((1.-cfl)*300.+4.*cfl*270.)/(1.+3.*cfl);
    const double arithmetic=(1.-cfl)*300.+cfl*270.;
    const double actual=state[target].q[HL]/state[target].q[CL];
    Check(std::abs(actual-expected)<1.e-10 && std::abs(actual-arithmetic)>.01,"specific heat mixed without its carrier");
    Column vacuum;
    vacuum.q[FineL]=.003;
    Mix(vacuum,1.,15.);
    Check(vacuum.q[FineL]==.003 && vacuum.q[FineU]==0.,"turbulent mixing in a vacuum");
    vacuum.q[HL]=1.;
    bool rejected=false;
    try{Mix(vacuum,1.,15.);}catch(const std::invalid_argument&){rejected=true;}
    Check(rejected && vacuum.q[HL]==1.,"heat accepted without carrier");
}

void Trial(int body,int rings,EFlow flow)
{
    const char* label=flow==EFlow::Still?"still":(flow==EFlow::Polar?"polar":"authored");
    FGlobe parent;parent.Initialize(body,rings);
    const int n=parent.CellCount();
    const double duration=flow==EFlow::Still?7200.:(flow==EFlow::Polar?
        (.5*UE_DOUBLE_PI*1000.*SurveyAtmosphere::GetPlanet(body).RadiusKm/60.):21600.);
    const int steps=int(std::ceil(duration/Dt));
    const double dt=duration/steps;
    const double rate=flow==EFlow::Still?1./7200.:1./21600.;
    Transport transport(parent,body,rings);
    State state(n);
    std::vector<FVector> wind(n);
    // Four independent carrier globes expose the unmodified advection operator
    // via AirDust. Each normalized aggregate is a passive kg/m� scalar here.
    std::array<FGlobe,4> controls;
    for(auto& c:controls)c.Initialize(body,rings,0.,false);
    std::array<TArray<double>,4> packed;
    for(int m=0;m<4;++m)controls[m].Pack(packed[m]);
    const std::array<double,4> scale{parent.Column(0).HeatCapacity(),parent.Column(0).AirHeat,.002,.003};
    double exactMin=1.e9, exactMax=0., minObserved=1.e9, maxObserved=0.;
    for(int i=0;i<n;++i)
    {
        auto& col=state[i];
        const auto normal=parent.Normal(i);
        const auto& base=parent.Column(i);
        const double cap=base.HeatCapacity()*(1.+.65*normal.X);
        const double mean=base.AirK()+6.*normal.Y;
        const double contrast=flow==EFlow::Still?25.:20.*normal.X+12.*normal.Z;
        auto t=LayeredMineral::Reconstruct(mean,contrast,Fraction);
        exactMin=std::min({exactMin,t.lower,t.upper});exactMax=std::max({exactMax,t.lower,t.upper});
        const double capL=Fraction*cap,capU=(1.-Fraction)*cap;
        // Strongly correlated mass and temperature exercise enthalpy weighting.
        col.q={capL,capU,capL*t.lower,capU*t.upper,
            .00002+.002*std::pow(std::max(0.,-normal.X),12),.0008*(1.+normal.Y),
            .0002*(1.+normal.Z),.003*std::pow(std::max(0.,normal.Y),8)};
        col.ground={.05+.01*normal.X,.08+.02*normal.Z};
        const auto total=Totals(col.q);
        for(int m=0;m<4;++m)packed[m][i*FGlobe::ValuesPerColumn+7]=total[m]/scale[m];
    }
    const State initial=state;
    const auto start=Global(state);
    for(int m=0;m<4;++m)controls[m].Unpack(packed[m]);
    const auto star=FVector(1.,.19,.08).GetSafeNormal();
    double maxCFL=0., maxRef=0., maxClosure=0., maxTempError=0., maxFineError=0.;
    double minPool=1.,maxGroundChange=0.,microseconds=0.;
    // Each failing horizon must be rejected before exposing partial state.
    std::vector<FVector> impulsive(n);
    for(int i=0;i<n;++i)impulsive[i]=60.*FVector::CrossProduct(FVector::YAxisVector,parent.Normal(i));
    bool rejected=false;
    try{transport.Advance(state,impulsive,1.e12);}catch(const std::invalid_argument&){rejected=true;}
    Check(rejected && state[0].q==initial[0].q,"unstable advective step accepted");
    for(int k=0;k<steps;++k)
    {
        for(int i=0;i<n;++i)
            wind[i]=flow==EFlow::Still?FVector::ZeroVector:(flow==EFlow::Polar?impulsive[i]:parent.Column(i).Wind);
        const auto begin=std::chrono::steady_clock::now();
        maxCFL=std::max(maxCFL,transport.Advance(state,wind,dt));
        for(auto& c:state) Mix(c,rate,dt);
        microseconds+=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count();
        const auto sun=SurveyWeather::SunAt(body,(k+.5)*dt,star);
        for(int m=0;m<4;++m)
        {
            auto& g=controls[m];auto& data=packed[m];data.Reset();g.Pack(data);
            for(int i=0;i<n;++i)
            {
                const int offset=i*FGlobe::ValuesPerColumn+9;
                data[offset]=wind[i].X;data[offset+1]=wind[i].Y;data[offset+2]=wind[i].Z;
            }
            g.Unpack(data);g.Step(dt,sun);
        }
        if(flow==EFlow::Evolving)parent.Step(dt,sun);
        for(int i=0;i<n;++i)
        {
            const auto& c=state[i];
            const double lower=c.q[HL]/c.q[CL],upper=c.q[HU]/c.q[CU];
            Check(std::isfinite(lower) && std::isfinite(upper),"undefined layer temperature");
            minObserved=std::min({minObserved,lower,upper});maxObserved=std::max({maxObserved,lower,upper});
            for(double value:c.q){Check(std::isfinite(value) && value>=0.,"invalid mobile pool");minPool=std::min(minPool,value);}
            const auto total=Totals(c.q);
            for(int m=0;m<4;++m)maxRef=std::max(maxRef,std::abs(total[m]/scale[m]-controls[m].Column(i).AirDust));
            for(int m=0;m<2;++m)maxGroundChange=std::max(maxGroundChange,std::abs(c.ground[m]-initial[i].ground[m]));
        }
        const auto sum=Global(state);
        for(int m=0;m<4;++m)maxClosure=std::max(maxClosure,std::abs(sum[m]/start[m]-1.));
    }
    if(flow==EFlow::Still)
        for(int i=0;i<n;++i)
        {
            const auto& c=state[i];
            maxTempError=std::max(maxTempError,std::abs(c.q[HL]/c.q[CL]-c.q[HU]/c.q[CU]-25.*std::exp(-rate*duration)));
            const auto& q=initial[i].q;
            const double eq=Fraction*(q[FineL]+q[FineU]);
            maxFineError=std::max(maxFineError,std::abs(c.q[FineL]-eq-(q[FineL]-eq)*std::exp(-rate*duration)));
        }
    Check(maxGroundChange==0. && maxClosure<1.e-11 && maxRef<1.e-10,"layer/parent aggregate or ground closure");
    Check(minObserved>=exactMin-1.e-8 && maxObserved<=exactMax+1.e-8,"temperature bounds");
    Check(maxTempError<1.e-8 && maxFineError<1.e-13,"closed vertical exact limit");
    std::printf("%s,%s,%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",SurveyAtmosphere::GetPlanet(body).Name,label,n,steps,
        dt,maxCFL,maxClosure,maxRef,maxGroundChange,minPool,minObserved,maxObserved,maxTempError,maxFineError,microseconds/steps);
}
}

int main()
{
    ExactFace();
    std::puts("planet,wind,cells,steps,dt_s,peak_outgoing_courant,max_relative_budget_error,max_native_normalized_column_difference,max_ground_change,min_mobile_value,min_layer_K,max_layer_K,stationary_contrast_error_K,stationary_fine_error_kg_m2,mean_exchange_us");
    for(int body=0;body<SurveyWeather::GlobeCount;++body)Trial(body,12,EFlow::Evolving);
    for(int rings:{6,12,24})Trial(0,rings,EFlow::Polar);
    Trial(0,12,EFlow::Still);
}
