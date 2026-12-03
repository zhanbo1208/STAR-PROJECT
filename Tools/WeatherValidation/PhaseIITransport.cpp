// Manufactured solid rotation using the production globe and all four dust policies.
#include "SurveyWeather.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using namespace SurveyWeather;
constexpr double Pi=UE_DOUBLE_PI;
struct FMethod { const char* Name; EDustAdvection Policy; };
constexpr FMethod Methods[]={{"donor",EDustAdvection::DonorCell},{"fct",EDustAdvection::FluxCorrected},
    {"linear_upwind",EDustAdvection::LinearUpwind},{"linear_centred",EDustAdvection::LinearCentred}};
struct FRoute { const char* Name; FVector Axis; };
enum class EField { Bell, Dipole, Constant };
const char* FieldName(EField Field)
{
    if (Field == EField::Bell) return "bell";
    return Field == EField::Dipole ? "dipole" : "constant";
}

// Midpoint quadrature in z=sin(latitude) and longitude integrates the initial
// compact plume over area. The smooth dipole cell average follows by integration.
double CellMean(int I,int Rings,EField Field,const FVector& Direction)
{
    constexpr double Scale=.001;
    if (Field==EField::Constant) return Scale;
    const int Sectors=2*Rings, Cells=2+Sectors*Rings;
    const bool Cap=I==0 || I==Cells-1;
    const double CapDz=2./Cells, Dz=Cap?CapDz:Sectors*CapDz;
    const double Low=I==0?-1.:(I==Cells-1?1.-CapDz:-1.+CapDz+((I-1)/Sectors)*Dz);
    const double Width=Cap?2.*Pi:2.*Pi/Sectors, Longitude=Cap?0.:((I-1)%Sectors)*Width;
    if (Field==EField::Dipole)
    {
        auto Primitive=[](double Z){Z=std::clamp(Z,-1.,1.);return .5*(Z*std::sqrt(1.-Z*Z)+std::asin(Z));};
        const double Horizontal=Cap?0.:(Primitive(Low+Dz)-Primitive(Low))*std::sin(.5*Width)/(.5*Width*Dz);
        const FVector Mean(Horizontal*std::cos(Longitude),Horizontal*std::sin(Longitude),Low+.5*Dz);
        return Scale*(1.+.7*Direction.Dot(Mean));
    }
    double Sum=0.;
    constexpr int Order=32;
    for(int J=0;J<Order;++J)
    {
        const double Z=Low+(J+.5)*Dz/Order, H=std::sqrt(1.-Z*Z);
        for(int K=0;K<Order;++K)
        {
            const double L=Longitude+((K+.5)/Order-.5)*Width;
            const double Angle=std::acos(std::clamp(Direction.Dot(FVector(H*std::cos(L),H*std::sin(L),Z)),-1.,1.));
            if(Angle<Pi/6.) Sum+=.5*(1.+std::cos(6.*Angle));
        }
    }
    return Scale*Sum/(Order*Order);
}

void Trial(const FMethod& Method,const FRoute& Route,int Rings,EField Field,int Subdivision)
{
    const auto PriorBytes=WeatherArrayBytes;
    FGlobe Globe;
    Globe.Initialize(0,Rings,0.,false,EFaceWind::IntegratedRotation,Method.Policy);
    const auto GlobeBytes=WeatherArrayBytes-PriorBytes;
    const int N=Globe.CellCount();
    const double Period=2.*Pi*1000.*SurveyAtmosphere::GetPlanet(0).RadiusKm/60.;
    const int Steps=4*Subdivision*int(std::ceil(Period/(4.*Globe.MaxStepSeconds())));
    const double Dt=Period/Steps;
    const FVector Start=-FVector::XAxisVector;
    std::vector<double> Initial(N);
    std::vector<FVector> Wind(N);
    double Low=1.,High=0.,Mass=0.;
    TArray<double> Packed;
    Globe.Pack(Packed);
    for(int I=0;I<N;++I)
    {
        Initial[I]=CellMean(I,Rings,Field,Start);
        Low=std::min(Low,Initial[I]);High=std::max(High,Initial[I]);Mass+=Initial[I];
        Wind[I]=60.*FVector::CrossProduct(Route.Axis,Globe.Normal(I));
        Packed[I*FGlobe::ValuesPerColumn+7]=Initial[I];
    }
    Globe.Unpack(Packed);
    double MinSeen=Low,MaxSeen=High,Drift=0.,CentroidError=0.,QuarterL2=0.;
    double TimedUS=0.;
    for(int S=1;S<=Steps;++S)
    {
        Packed.Reset();Globe.Pack(Packed);
        for(int I=0;I<N;++I)
        {
            const int O=I*FGlobe::ValuesPerColumn;
            Packed[O+9]=Wind[I].X;Packed[O+10]=Wind[I].Y;Packed[O+11]=Wind[I].Z;
        }
        Globe.Unpack(Packed);
        const auto Before=std::chrono::steady_clock::now();
        Globe.Step(Dt,FVector::XAxisVector);
        TimedUS+=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-Before).count();
        double Total=0.;
        FVector Moment=FVector::ZeroVector;
        const FVector Quarter=FVector::CrossProduct(Route.Axis,Start);
        for(int I=0;I<N;++I)
        {
            const double Q=Globe.Column(I).AirDust;
            if(!std::isfinite(Q)) throw std::runtime_error("nonfinite tracer");
            MinSeen=std::min(MinSeen,Q);MaxSeen=std::max(MaxSeen,Q);Total+=Q;
            if(S==Steps/4 && Field!=EField::Constant)
            {
                Moment+=Q*Globe.Normal(I);
                const double Diff=(Q-CellMean(I,Rings,Field,Quarter))/.001;
                QuarterL2+=Diff*Diff/N;
            }
        }
        Drift=std::max(Drift,std::abs(Total/Mass-1.));
        if(S==Steps/4 && Field!=EField::Constant)
            CentroidError=std::atan2(FVector::CrossProduct(Quarter,Moment).Size(),Quarter.Dot(Moment))*180./Pi;
    }
    double L1=0.,L2=0.,Peak=0.;
    for(int I=0;I<N;++I)
    {
        const double Q=Globe.Column(I).AirDust,Err=(Q-Initial[I])/.001;
        L1+=std::abs(Q-Initial[I])/Mass;L2+=Err*Err/N;Peak=std::max(Peak,Q);
    }
    std::printf("%s,%s,%d,%s,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%zu\n",
        FieldName(Field),Route.Name,N,Method.Name,Steps,Dt,MinSeen,MaxSeen-High,Drift,CentroidError,
        Peak/High,L1,std::sqrt(L2),std::sqrt(QuarterL2),TimedUS/Steps,GlobeBytes);
    std::fflush(stdout);
    if(MinSeen<0. || MaxSeen-High>2.e-14 || Drift>1.e-11 || !std::isfinite(L1))
        throw std::runtime_error("bound or conservation regression");
    if(Field==EField::Constant && L1>1.e-12) throw std::runtime_error("constant-field regression");
    if(Field!=EField::Constant && CentroidError>20.) throw std::runtime_error("centroid direction regression");
}
void ExportRemapFixture()
{
    std::puts("body,rings,cell,nitrogen_kg_m2,co2_kg_m2,inert_kg_m2,condensed_n_kg_m2,condensed_co2_kg_m2,air_heat_j_m2,air_dust_kg_m2,surface_dust_kg_m2");
    for(int Body=0;Body<GlobeCount;++Body)
    {
        FGlobe Globe;
        Globe.Initialize(Body);
        const auto InitialSun=FVector(1.,.19,.08).GetSafeNormal();
        for(int Step=0;Step<5760;++Step)
            Globe.Step(15.,SunAt(Body,(Step+.5)*15.,InitialSun));
        for(int I=0;I<Globe.CellCount();++I)
        {
            const auto& C=Globe.Column(I);
            std::printf("%d,12,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n",
                Body,I,C.Nitrogen,C.CarbonDioxide,C.Inert,C.CondensedN,C.CondensedCO2,C.AirHeat,C.AirDust,C.SurfaceDust);
        }
    }
}

void GridLimits()
{
    // Exercise every supported mesh. Adjacent columns carry abrupt opposing
    // winds, zero-to-peak mineral fronts and initially near-empty donor cells.
    std::puts("rings,cells,scheme,substeps,max_step_s,min_kg_m2,max_relative_inventory_error,default_reinit_parity");
    for(int Rings=4;Rings<=48;++Rings)
    {
        for(int Id=2;Id<4;++Id)
        {
            FGlobe Globe;
            Globe.Initialize(1,Rings,1.e6,false,EFaceWind::IntegratedRotation,Methods[Id].Policy);
            TArray<double> State;
            Globe.Pack(State);
            double Original=0.;
            std::uint32_t Seed=0x9e3779b9u;
            // Standard fixed unsigned arithmetic, independent of random-library implementation.
            auto Uniform=[&](){Seed=1664525u*Seed+1013904223u;return double(Seed)/4294967296.;};
            for(int I=0;I<Globe.CellCount();++I)
            {
                const int O=I*FGlobe::ValuesPerColumn;
                const FVector N=Globe.Normal(I),East=EastAt(N),North=FVector::CrossProduct(N,East);
                const double Angle=2.*Pi*Uniform();
                const FVector Wind=95.99*(std::cos(Angle)*East+std::sin(Angle)*North);
                const double U=Uniform();
                State[O+7]=U<.33?0.:(U<.66?1.e-23:U);
                Original+=State[O+7];
                State[O+9]=Wind.X;State[O+10]=Wind.Y;State[O+11]=Wind.Z;
            }
            if(!FGlobe::ValidData(State,Rings)) throw std::runtime_error("invalid adversarial input");
            Globe.Unpack(State);
            double MinDust=1.,MaxError=0.;
            for(int Step=0;Step<32;++Step)
            {
                Globe.Step(Globe.MaxStepSeconds(),FVector::XAxisVector);
                double Mass=0.;
                for(int I=0;I<Globe.CellCount();++I)
                {
                    const double Q=Globe.Column(I).AirDust;
                    if(!std::isfinite(Q) || Q<0.) throw std::runtime_error("convergent wind positivity");
                    Mass+=Q; MinDust=std::min(MinDust,Q);
                }
                MaxError=std::max(MaxError,std::abs(Mass/Original-1.));
            }
            if(MaxError>1.e-11) throw std::runtime_error("convergent wind mineral conservation");
            const double TestedStep=Globe.MaxStepSeconds();
            // Reinitializing an experimental globe must clear every active policy and history.
            Globe.Initialize(1,Rings);
            FGlobe Fresh;
            Fresh.Initialize(1,Rings);
            Globe.Step(15.,FVector::XAxisVector);
            Fresh.Step(15.,FVector::XAxisVector);
            TArray<double> A,B;
            Globe.Pack(A); Fresh.Pack(B);
            if(A!=B) throw std::runtime_error("default differs after experimental initialization");
            std::printf("%d,%d,%s,32,%.9g,%.9g,%.9g,1\n",Rings,Globe.CellCount(),Methods[Id].Name,
                TestedStep,MinDust,MaxError);
        }
    }
}

void Costs()
{
    constexpr int Blocks=31, StepsPerBlock=32, Repeats=4;
    std::puts("cells,scheme,block_means,steps_per_block,median_us,p95_us,host_array_bytes");
    for(int Rings:{6,12,24})
    {
        std::array<std::vector<double>,4> Results;
        std::array<std::size_t,4> Bytes{};
        // Rotate execution order. Independent runs all use the same evolving Meridian scenario.
        for(int Rep=0;Rep<Repeats;++Rep)
            for(int Slot=0;Slot<4;++Slot)
            {
                const int Id=(Slot+Rep)%4;
                const auto StartBytes=WeatherArrayBytes;
                FGlobe Globe;
                Globe.Initialize(0,Rings,800.,true,EFaceWind::IntegratedRotation,Methods[Id].Policy);
                for(int I=0; I<240; ++I) Globe.Step(15.,FVector::XAxisVector);
                Bytes[Id]=WeatherArrayBytes-StartBytes;
                for(int B=0;B<Blocks;++B)
                {
                    const auto Start=std::chrono::steady_clock::now();
                    for(int S=0;S<StepsPerBlock;++S) Globe.Step(15.,FVector::XAxisVector);
                    const double Elapsed=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-Start).count();
                    Results[Id].push_back(Elapsed/StepsPerBlock);
                }
                if(WeatherArrayBytes-StartBytes!=Bytes[Id])
                    throw std::runtime_error("steady-state array footprint changed");
            }
        for(int Id=0;Id<4;++Id)
        {
            auto& Times=Results[Id];
            std::sort(Times.begin(),Times.end());
            const auto N=Times.size();
            const double Median=.5*(Times[(N-1)/2]+Times[N/2]);
            std::printf("%d,%s,%zu,%d,%.9g,%.9g,%zu\n",2*Rings*Rings+2,Methods[Id].Name,N,
                StepsPerBlock,Median,Times[std::size_t(std::ceil(.95*N))-1],Bytes[Id]);
        }
    }
}
}

int main(int Argc,char** Argv)
{
    if(Argc==2 && std::string_view(Argv[1])=="limits")
    {
        GridLimits();
        return 0;
    }
    if(Argc==2 && std::string_view(Argv[1])=="remap-fixture")
    {
        ExportRemapFixture();
        return 0;
    }
    if(Argc==2 && std::string_view(Argv[1])=="cost")
    {
        Costs();
        return 0;
    }
    const bool Quick=Argc>1 && std::string_view(Argv[1])=="quick";
    if(Argc>1 && !Quick) return 2;
    std::puts("field,route,cells,scheme,steps,dt_s,min_kg_m2,max_excess_kg_m2,max_relative_inventory_error,quarter_centroid_deg,peak_retention,full_relative_l1,full_scaled_rms,quarter_scaled_rms,mean_step_us,host_array_bytes");
    for(const FRoute Route:{FRoute{"z",{0.,0.,1.}},FRoute{"y",{0.,1.,0.}},FRoute{"oblique",{0.,.6,.8}}})
        for(const int Rings:{6,12,24})
            for(const auto& Method:Methods)
            {
                if(Quick && (Rings!=12 || std::string_view(Route.Name)!="y")) continue;
                Trial(Method,Route,Rings,EField::Bell,1);
                Trial(Method,Route,Rings,EField::Dipole,1);
                if(!Quick && Rings==12 && std::string_view(Route.Name)=="y")
                {
                    Trial(Method,Route,Rings,EField::Constant,1);
                    Trial(Method,Route,Rings,EField::Dipole,2);
                }
            }
}
