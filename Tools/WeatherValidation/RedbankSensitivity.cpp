// Bound the experimental Redbank inlet against matched vertical capture profiles.
#include "RedbankDust.h"
#include "FerrumSurface.h"
#include "SurveyWeather.h"
#include "RedbankTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

// Terrain geometry and color queries share a translation unit. The experiment
// must never enter the unrelated material path, which requires the renderer.
FLinearColor FerrumSurface::Albedo(const FVector&)
{
    throw std::logic_error("Unexpected Ferrum terrain material query");
}

namespace
{
using namespace SurveyWeather;

enum class EProfile { Exponential, TopHat, Triangular };

const char* Name(EProfile Profile)
{
    switch (Profile)
    {
    case EProfile::Exponential: return "exponential";
    case EProfile::TopHat: return "top_hat";
    case EProfile::Triangular: return "triangular";
    }
    throw std::logic_error("Unknown capture profile");
}

double Efficiency(EProfile Profile,double HeightM,double DepthM)
{
    if (HeightM<0.) return 0.;
    switch (Profile)
    {
    case EProfile::Exponential: return std::exp(-HeightM/DepthM);
    case EProfile::TopHat: return HeightM<DepthM ? 1. : 0.;
    case EProfile::Triangular: return FMath::Max(0.,1.-HeightM/(2.*DepthM));
    }
    return 0.;
}

// All three efficiency kernels integrate to DepthM before multiplication by
// parent density. This makes their near-surface reach directly comparable.
double CaptureFraction(EProfile Profile,double FloorM,double ParentHeightM,double DepthM)
{
    if (!(FloorM>=0.) || !(ParentHeightM>0.) || !(DepthM>0.))
        throw std::runtime_error("Invalid sensitivity profile");
    const double Surface=std::exp(-FloorM/ParentHeightM);
    const double Ratio=DepthM/ParentHeightM;
    switch (Profile)
    {
    case EProfile::Exponential:
        return Surface*Ratio/(1.+Ratio);
    case EProfile::TopHat:
        return Surface*-std::expm1(-Ratio);
    case EProfile::Triangular:
    {
        const double A=2.*Ratio;
        const double Shape=A<1.e-3 ? A/2.-A*A/6.+A*A*A/24.-A*A*A*A/120.
            : 1.-(-std::expm1(-A))/A;
        return Surface*Shape;
    }
    }
    return 0.;
}

double MidpointReference(EProfile Profile,double FloorM,double ParentHeightM,double DepthM)
{
    constexpr int Intervals=65536;
    const double Span=Profile==EProfile::Exponential ? 40.*DepthM :
        (Profile==EProfile::TopHat ? DepthM : 2.*DepthM);
    const double Step=Span/Intervals;
    long double Sum=0.;
    for (int I=0; I<Intervals; ++I)
    {
        const double Height=(I+.5)*Step;
        Sum+=std::exp(-(FloorM+Height)/ParentHeightM)/ParentHeightM*
            Efficiency(Profile,Height,DepthM);
    }
    return static_cast<double>(Sum*Step);
}

double TerrainCapture(EProfile Profile,double ParentHeightM,double DepthM)
{
    constexpr int Samples=928;
    constexpr double West=76., Middle=105., HalfWidth=29.;
    RedbankTerrain::FSiteFrame Frame;
    long double Weighted=0., WeightSum=0.;
    for (int I=0; I<Samples; ++I)
    {
        const double East=West+(I+.5)*(2.*HalfWidth/Samples);
        const double FloorM=.01*Frame.InletPositionCm(East).Size()-
            SurveySystem::RadiusM(RedbankTerrain::FSiteFrame::Body);
        const double Weight=1.-std::abs(East-Middle)/HalfWidth;
        Weighted+=Weight*CaptureFraction(Profile,FloorM,ParentHeightM,DepthM);
        WeightSum+=Weight;
    }
    return static_cast<double>(Weighted/WeightSum);
}

struct FExchangeResult
{
    double ImportedKg=0., ExportedKg=0., FinalRoadKg=0., ResidualKg=0.;
};

FExchangeResult RunExchange(double Capture)
{
    constexpr int Ferrum=1, Rings=12;
    FGlobe Globe;
    Globe.Initialize(Ferrum,Rings);
    FRedbankDust Road;
    Road.Reset();
    const auto& Planet=SurveyAtmosphere::GetPlanet(Ferrum);
    const double RadiusM=Planet.RadiusKm*1000.;
    const double SouthEdge=FRedbankDust::NorthEdgeM-FRedbankDust::Bands*FRedbankDust::WidthM;
    const int Inlet=Globe.ContainingCell({-RadiusM,-105.,FRedbankDust::NorthEdgeM});
    const int Outlet=Globe.ContainingCell({-RadiusM,-105.,SouthEdge});
    if (Inlet<0 || Outlet<0 || Inlet==Outlet) throw std::runtime_error("Boundary ownership");

    const double Area=Globe.AreaM2();
    long double AppliedKg=0.;
    FExchangeResult Result;
    TArray<double> State;
    for (int T=0; T<1080; T+=15)
    {
        const double NorthWind=Globe.Read(-FVector::XAxisVector).Wind.Z;
        const double OldInlet=Globe.Column(Inlet).AirDust;
        const double OldOutlet=Globe.Column(Outlet).AirDust;
        const auto Flux=Road.StepOpen(15.,T,NorthWind,OldInlet*Capture,OldInlet*Area);
        Result.ImportedKg+=Flux.ImportedKg;
        Result.ExportedKg+=Flux.ExportedKg;
        State.Reset();
        Globe.Pack(State);
        constexpr int AirDustOffset=7;
        State[Inlet*FGlobe::ValuesPerColumn+AirDustOffset]-=Flux.ImportedKg/Area;
        State[Outlet*FGlobe::ValuesPerColumn+AirDustOffset]+=Flux.ExportedKg/Area;
        if (!FGlobe::ValidData(State,Rings)) throw std::runtime_error("Negative parent donor");
        Globe.Unpack(State);
        AppliedKg+=((static_cast<long double>(Globe.Column(Inlet).AirDust)-OldInlet)+
            (static_cast<long double>(Globe.Column(Outlet).AirDust)-OldOutlet))*Area;
        Globe.Step(15.,SunAt(Ferrum,T+7.5,FVector::XAxisVector));
    }
    Result.FinalRoadKg=Road.MassKg();
    Result.ResidualKg=static_cast<double>(AppliedKg+Result.FinalRoadKg-320.);
    if (!(Result.ImportedKg>0. && Result.ExportedKg>0. &&
          std::abs(Result.FinalRoadKg-(320.+Result.ImportedKg-Result.ExportedKg))<2.e-10 &&
          std::abs(Result.ResidualKg)<2.e-6))
        throw std::runtime_error("Sensitivity exchange ledger");
    return Result;
}
}

int main()
{
    constexpr double Depths[]={.25,.5,1.,3.,10.,30.};
    constexpr EProfile Profiles[]={EProfile::Exponential,EProfile::TopHat,EProfile::Triangular};
    const auto& Planet=SurveyAtmosphere::GetPlanet(1);
    const double ParentH=SurveyAtmosphere::DustToGasScaleHeight*
        SurveyAtmosphere::Sample(Planet,0.,0.).ScaleHeightM;
    const auto Terrain=RedbankTerrain::SampleFace(928,ParentH);
    double Baseline=0., MinimumImport=1.e9, MaximumImport=0.;
    std::puts("profile,capture_depth_m,parent_dust_scale_m,terrain_effective_altitude_m,"
        "terrain_capture_fraction,datum_capture_fraction,terrain_to_datum_ratio,"
        "analytic_reference_relative_error,imported_kg,exported_kg,final_road_inventory_kg,"
        "combined_inventory_residual_kg");
    for (EProfile Profile : Profiles)
        for (double Depth : Depths)
        {
            const double Fraction=TerrainCapture(Profile,ParentH,Depth);
            const double Datum=CaptureFraction(Profile,0.,ParentH,Depth);
            const double Analytic=CaptureFraction(Profile,Terrain.EquivalentM,ParentH,Depth);
            const double Reference=MidpointReference(Profile,Terrain.EquivalentM,ParentH,Depth);
            const double Relative=std::abs(Analytic/Reference-1.);
            if (!(Fraction>0. && Fraction<1. && Relative<2.e-8 &&
                  std::abs(Fraction/Analytic-1.)<2.e-7))
                throw std::runtime_error("Vertical sensitivity quadrature");
            const auto Exchange=RunExchange(Fraction);
            if (Profile==EProfile::Exponential && Depth==3.) Baseline=Exchange.ImportedKg;
            MinimumImport=std::min(MinimumImport,Exchange.ImportedKg);
            MaximumImport=std::max(MaximumImport,Exchange.ImportedKg);
            std::printf("%s,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g\n",
                Name(Profile),Depth,ParentH,Terrain.EquivalentM,Fraction,Datum,Fraction/Datum,
                Relative,Exchange.ImportedKg,Exchange.ExportedKg,Exchange.FinalRoadKg,
                Exchange.ResidualKg);
        }
    if (!(Baseline>.04 && Baseline<.05 && MinimumImport<Baseline/10. && MaximumImport>Baseline*9.))
        throw std::runtime_error("Capture-depth sensitivity was not exercised");
}
