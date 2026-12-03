// Check the opt-in face rule with a tilted solid rotation and a nonrigid
// divergence-free flow from the quadratic streamfunction (a.n)*(b.n).
#include "SurveyWeather.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string_view>

using namespace SurveyWeather;
namespace
{
constexpr double WindScale = 60.;
const FVector Axis = FVector{.8, .6, 0.}.GetSafeNormal();
const FVector Other = FVector{.1, -.2, 1.}.GetSafeNormal();
double Bell(const FVector& N)
{
    const double Angle = std::acos(std::clamp(-N.X, -1., 1.));
    return Angle < UE_DOUBLE_PI/6. ? .5*(1.+std::cos(6.*Angle)) : 0.;
}
double Run(int Rings, EFaceWind Rule, bool Quadratic)
{
    FGlobe Globe;
    Globe.Initialize(0, Rings, 0., false, Rule);
    const double Radius = SurveyAtmosphere::GetPlanet(0).RadiusKm*1000.;
    const double End = Quadratic ? 30. : 2.*UE_DOUBLE_PI*Radius/WindScale;
    // AirDust transports a uniform field. SurfaceDust is immobile when exchange is off,
    // so run a second tracer column by using inert gas to carry a positive cosine bell.
    TArray<double> State;
    Globe.Pack(State);
    TArray<FVector> Winds;
    TArray<double> InitialInert;
    for (int I = 0; I < Globe.CellCount(); ++I)
    {
        const FVector N = Globe.Normal(I);
        const FVector Gradient = Quadratic ? Axis*Other.Dot(N)+Other*Axis.Dot(N) : Axis;
        Winds.Add(WindScale*FVector::CrossProduct(Gradient, N));
        const int Offset = FGlobe::ValuesPerColumn*I;
        State[Offset+7] = .02;
        State[Offset+2] = 1. + Bell(N);
        InitialInert.Add(State[Offset+2]);
    }
    Globe.Unpack(State);
    const double Initial = Globe.Inventory().Inert;
    for (double T=0.; T<End; )
    {
        State.Reset();
        Globe.Pack(State);
        for (int I=0; I<Globe.CellCount(); ++I)
        {
            const int Offset = FGlobe::ValuesPerColumn*I;
            State[Offset+9]=Winds[I].X;
            State[Offset+10]=Winds[I].Y;
            State[Offset+11]=Winds[I].Z;
        }
        Globe.Unpack(State);
        const double Dt = std::min(30., End-T);
        Globe.Step(Dt, FVector::XAxisVector);
        T+=Dt;
    }
    double MaxUniformError=0., BellError=0.;
    for (int I=0; I<Globe.CellCount(); ++I)
    {
        const auto& Col=Globe.Column(I);
        if (!std::isfinite(Col.AirDust) || Col.AirDust<0. || Col.Inert<0.)
            throw std::runtime_error("Negative or invalid tracer");
        MaxUniformError=std::max(MaxUniformError,std::abs(Col.AirDust/.02-1.));
        BellError+=std::pow(Col.Inert-InitialInert[I],2);
    }
    const double MassDrift=std::abs(Globe.Inventory().Inert/Initial-1.);
    if ((!Quadratic && Rule==EFaceWind::IntegratedRotation && MaxUniformError>5.e-12) || MassDrift>1.e-11)
        throw std::runtime_error("Tilted conservation failure");
    // A one-step normalized divergence is meaningful for the nonlinear flow.
    std::printf("%d,%s,%s,%.10g,%.10g,%.10g\n",Rings,
        Rule==EFaceWind::IntegratedRotation?"integrated":"centre", Quadratic?"quadratic":"rigid",
        Quadratic?MaxUniformError*Radius/(End*WindScale):MaxUniformError,
        std::sqrt(BellError/Globe.CellCount()),MassDrift);
    return MaxUniformError;
}
void Stress(EDustAdvection DustMethod)
{
    std::puts("body,steps,min_ground_K,max_ground_K,peak_wind_m_s,inventory_relative_error");
    for (int Body=0; Body<GlobeCount; ++Body)
    {
        FGlobe Globe;
        Globe.Initialize(Body,12,800.,true,EFaceWind::IntegratedRotation,DustMethod);
        const auto Initial=Globe.Inventory();
        double MinGround=1000.,MaxGround=0.,MaxWind=0.;
        const auto& Profile=SurveyAtmosphere::GetPlanet(Body);
        constexpr double Dt=15.;
        const int Steps=int(10.*Profile.RotationHours*3600./Dt);
        const FVector Sun=FVector{1.,.19,.08}.GetSafeNormal();
        for (int I=0; I<Steps; ++I)
        {
            Globe.Step(Dt,SunAt(Body,(I+.5)*Dt,Sun));
            if (I%240==0 || I==Steps-1)
            {
                for (int J=0; J<Globe.CellCount(); ++J)
                {
                    const auto& C=Globe.Column(J);
                    if (!(C.GroundK>20. && C.GroundK<1000. && C.AirDust>=0. && C.SurfaceDust>=0.))
                        throw std::runtime_error("Invalid integrated field");
                    MinGround=std::min(MinGround,C.GroundK);
                    MaxGround=std::max(MaxGround,C.GroundK);
                    MaxWind=std::max(MaxWind,C.Wind.Size());
                }
            }
        }
        const auto End=Globe.Inventory();
        auto Relative=[](double A,double B){return std::abs(A-B)/std::max(1.,std::abs(A));};
        const double Error=std::max({Relative(Initial.Inert,End.Inert),Relative(Initial.Dust,End.Dust),
            Relative(Initial.Nitrogen,End.Nitrogen),Relative(Initial.CarbonDioxide,End.CarbonDioxide)});
        TArray<double> Packed;
        Globe.Pack(Packed);
        if (Error>1.e-11 || !FGlobe::ValidData(Packed)) throw std::runtime_error("Inventory or state");
        FGlobe Restored;
        Restored.Initialize(Body,12,800.,true,EFaceWind::IntegratedRotation,DustMethod);
        Restored.Unpack(Packed);
        const FVector NextSun=SunAt(Body,(Steps+.5)*Dt,Sun);
        Globe.Step(Dt,NextSun);
        Restored.Step(Dt,NextSun);
        TArray<double> Reference,Actual;
        Globe.Pack(Reference);
        Restored.Pack(Actual);
        if (Reference!=Actual) throw std::runtime_error("Snapshot restart");
        std::printf("%d,%d,%.10g,%.10g,%.10g,%.10g\n",Body,Steps,MinGround,MaxGround,MaxWind,Error);
    }
}
void Cost(bool CompareDust)
{
    std::puts(CompareDust ? "rings,donor_us,limited_us" : "rings,centre_us,integrated_us");
    for (int Rings : {6,12,24})
    {
        double Times[2][5];
        for (int Rep=0; Rep<5; ++Rep)
            for (int Q=0; Q<2; ++Q)
            {
                const int Method=(Q+Rep)%2;
                FGlobe Globe;
                const auto Wind = (CompareDust || Method) ? EFaceWind::IntegratedRotation : EFaceWind::CentreAverage;
                const auto Dust = (CompareDust && Method) ? EDustAdvection::FluxCorrected : EDustAdvection::DonorCell;
                Globe.Initialize(0,Rings,800.,true,Wind,Dust);
                for (int I=0; I<250; ++I) Globe.Step(15.,FVector::XAxisVector);
                const auto T=std::chrono::steady_clock::now();
                for (int I=0; I<2000; ++I) Globe.Step(15.,FVector::XAxisVector);
                Times[Method][Rep]=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-T).count()/2000.;
            }
        for (auto& Row : Times) std::sort(Row,Row+5);
        std::printf("%d,%.6f,%.6f\n",Rings,Times[0][2],Times[1][2]);
    }
}
}
int main(int argc,char** argv)
{
    const std::string_view Mode = argc>1 ? argv[1] : "transport";
    if (Mode=="stress" || Mode=="stress-dust")
    {
        Stress(Mode=="stress-dust" ? EDustAdvection::FluxCorrected : EDustAdvection::DonorCell);
        return 0;
    }
    if (Mode=="stress-linear-upwind" || Mode=="stress-linear-centred")
    {
        Stress(Mode=="stress-linear-upwind" ? EDustAdvection::LinearUpwind : EDustAdvection::LinearCentred);
        return 0;
    }
    if (Mode=="cost" || Mode=="cost-dust") { Cost(Mode=="cost-dust"); return 0; }
    if (Mode!="transport") throw std::runtime_error("Expected transport, stress, stress-dust, stress-linear-upwind, stress-linear-centred, cost or cost-dust");
    std::puts("rings,face_rule,flow,uniform_error_or_dimensionless_divergence,tracer_rms,mass_relative_drift");
    for (int R : {6,12,24})
    {
        double Nonrigid[2];
        for (int I=0; I<2; ++I)
        {
            const auto Method=I ? EFaceWind::IntegratedRotation : EFaceWind::CentreAverage;
            Run(R,Method,false);
            Nonrigid[I]=Run(R,Method,true);
        }
        if (Nonrigid[1]>=.5*Nonrigid[0]) throw std::runtime_error("Manufactured nonlinear flow");
    }
}
