#pragma once
#include "../LayeredMineral/Column.h"
#include "SurveyWeather.h"
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

// Research state. Every mobile quantity is extensive per unit area. The two
// layers share one horizontal wind. Ground stock never enters a horizontal face.
namespace LayerTransport
{
constexpr int CL=0, CU=1, HL=2, HU=3, FineL=4, FineU=5, CoarseL=6, CoarseU=7;
using Mobile=std::array<double,8>;
struct Column { Mobile q{}; std::array<double,2> ground{}; };
using State=std::vector<Column>;
struct Face { int a,b; FVector across; double lengthOverArea; };

class Transport
{
    std::vector<Face> faces;
    std::vector<double> outward,volumes;
    State next;
public:
    Transport(const SurveyWeather::FGlobe& parent,int body,int rings)
        : outward(parent.CellCount()),next(parent.CellCount())
    {
        const int sectors=2*rings, n=parent.CellCount();
        if(rings<4 || rings>48 || n!=rings*sectors+2) throw std::invalid_argument("incompatible native grid");
        const double radius=1000.*SurveyAtmosphere::GetPlanet(body).RadiusKm;
        const double cap=2./n,dz=sectors*cap,dl=2.*UE_DOUBLE_PI/sectors;
        auto add=[&](int a,int b,double angularLength){
            faces.push_back({a,b,(parent.Normal(b)-parent.Normal(a)).GetSafeNormal(),
                radius*angularLength/parent.AreaM2()});
        };
        // Same finite-volume faces and order as the native default kernel. This
        // independent extraction is checked each step against native passive tracers.
        for(int j=0;j<rings;++j)
        {
            const double low=-1.+cap+j*dz,high=low+dz;
            for(int k=0;k<sectors;++k)
            {
                const int a=1+j*sectors+k;
                add(a,1+j*sectors+(k+1)%sectors,std::asin(high)-std::asin(low));
                if(j==0) add(0,a,std::sqrt(1.-low*low)*dl);
                add(a,j+1==rings?n-1:a+sectors,std::sqrt(1.-high*high)*dl);
            }
        }
        volumes.resize(faces.size());
    }

    double Advance(State& state,const std::vector<FVector>& wind,double dt)
    {
        if(state.size()!=next.size() || wind.size()!=next.size() || !std::isfinite(dt) || dt<0.)
            throw std::invalid_argument("invalid horizontal step");
        std::fill(outward.begin(),outward.end(),0.);
        for(std::size_t i=0;i<faces.size();++i)
        {
            const auto& f=faces[i];
            const double v=(.5*(wind[f.a]+wind[f.b])).Dot(f.across)*f.lengthOverArea*dt;
            if(!std::isfinite(v)) throw std::invalid_argument("invalid face wind");
            volumes[i]=v;
            outward[v>=0.?f.a:f.b]+=std::abs(v);
        }
        const double bound=*std::max_element(outward.begin(),outward.end());
        if(bound>1.) throw std::invalid_argument("donor CFL exceeded");
        next=state;
        for(std::size_t i=0;i<faces.size();++i)
        {
            const auto& f=faces[i];
            const auto& donor=state[volumes[i]>=0.?f.a:f.b].q;
            for(std::size_t m=0;m<donor.size();++m)
            {
                const double transfer=volumes[i]*donor[m];
                next[f.a].q[m]-=transfer;
                next[f.b].q[m]+=transfer;
            }
        }
        next.swap(state);
        return bound;
    }
};

// Closed vertical relaxation only. Ground exchange, phase changes and radiative
// sources require separate ledgers and are intentionally absent from this experiment.
inline void Mix(Column& column,double rate,double dt)
{
    auto& q=column.q;
    if(!std::isfinite(rate) || !std::isfinite(dt) || rate<0. || dt<0.)
        throw std::invalid_argument("invalid vertical exchange");
    if(q[CL]==0. && q[CU]==0. && q[HL]==0. && q[HU]==0.) return; // no carrier for turbulent transfer
    if(!(q[CL]>0. && q[CU]>0.)) throw std::invalid_argument("layer heat without positive carrier capacities");
    const double capacity=q[CL]+q[CU], fraction=q[CL]/capacity;
    const double energy=q[HL]+q[HU], mean=energy/capacity;
    const double contrast=q[HL]/q[CL]-q[HU]/q[CU];
    const auto temperatures=LayeredMineral::Reconstruct(mean,
        LayeredMineral::AdvanceContrast(contrast,rate,0.,dt),fraction);
    q[HL]=q[CL]*temperatures.lower;
    q[HU]=energy-q[HL];
    for(int lower:{FineL,CoarseL})
    {
        LayeredMineral::Bin bin{0.,q[lower],q[lower+1]};
        LayeredMineral::Mix(bin,fraction,rate,dt);
        q[lower]=bin.lower;q[lower+1]=bin.upper;
    }
}
}
