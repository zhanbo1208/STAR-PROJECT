// Audit the optional vertical inlet closure against sampled optics and a two-way Ferrum run.
#include "RedbankDust.h"
#include "FerrumSurface.h"
#include "SurveyWeather.h"
#include "RedbankTerrain.h"
#include <string_view>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

// Terrain geometry and color queries share a translation unit. Fail if the probe
// ever takes the unrelated material path, which requires the engine renderer.
FLinearColor FerrumSurface::Albedo(const FVector&)
{
    throw std::logic_error("Unexpected Ferrum terrain material query");
}

namespace
{
using namespace SurveyWeather;

// Build a known nonempty road band. The ratio of extinction samples recovers the
// road's normalized envelope independently of its internal dust-height constant.
FRedbankDust ReferenceBand()
{
    FRedbankDust Band;
    TArray<double> State;
    Band.Pack(State);
    State[0]-=1.;
    State[2]=1.;
    if (!Band.Unpack(State)) throw std::runtime_error("Reference band initialization");
    return Band;
}

double IntegratedCapture(double FloorM,double ParentHeightM)
{
    static const FRedbankDust Band=ReferenceBand();
    const double AtFloor=Band.Extinction(105.,39.,0.);
    const double Bottom=std::max(0.,-FloorM);
    // Positive integrand on [bottom,infinity). The tail beyond 120 m is negligible
    // for the authored road profile. Simpson spacing also resolves thin test parents.
    const double Span=std::min(120.,45.*ParentHeightM);
    constexpr int Intervals=2048;
    const double Dz=Span/Intervals;
    double Sum=0.;
    for (int I=0; I<=Intervals; ++I)
    {
        const double H=Bottom+I*Dz;
        const double Ambient=std::exp(-(FloorM+H)/ParentHeightM)/ParentHeightM;
        const double Capture=Band.Extinction(105.,39.,H)/AtFloor;
        const int Weight=(I==0 || I==Intervals) ? 1 : (I%2 ? 4 : 2);
        Sum+=Weight*Ambient*Capture;
    }
    return Sum*Dz/3.;
}

void CheckVerticalLimits()
{
    for (double H : {.3,3.,30.,1000.})
        for (double Floor : {-4.,0.,.5*H})
        {
            const double Fraction=FRedbankDust::InletCaptureFraction(Floor,H);
            const double Reference=IntegratedCapture(Floor,H);
            if (!(Fraction>=0. && Fraction<=1. && std::abs(Fraction/Reference-1.)<3.e-8))
                throw std::runtime_error("Incorrect vertical profile overlap");
        }
    const double Nan=std::numeric_limits<double>::quiet_NaN();
    if (FRedbankDust::InletCaptureFraction(Nan,1.)!=0. ||
        FRedbankDust::InletCaptureFraction(0.,0.)!=0. ||
        FRedbankDust::InletCaptureFraction(0.,-1.)!=0. ||
        FRedbankDust::InletCaptureFraction(0.,Nan)!=0.)
        throw std::runtime_error("Invalid vertical profile");
}

// Height sensitivity at the Redbank site. Terrain heights are controlled inputs.
// The existing exchange probe already checks endpoint ownership on these rings.
double Run(int Rings,double FloorM)
{
    constexpr int Ferrum=1;
    FGlobe Globe;
    Globe.Initialize(Ferrum,Rings);
    FRedbankDust Road;
    Road.Reset();
    const auto& Planet=SurveyAtmosphere::GetPlanet(Ferrum);
    const double ParentH=SurveyAtmosphere::DustToGasScaleHeight *
        SurveyAtmosphere::Sample(Planet,0.,0.).ScaleHeightM;
    const double Fraction=FRedbankDust::InletCaptureFraction(FloorM,ParentH);
    const double Reference=IntegratedCapture(FloorM,ParentH);
    const double RadiusM=Planet.RadiusKm*1000.;
    const double SouthEdge=FRedbankDust::NorthEdgeM-FRedbankDust::Bands*FRedbankDust::WidthM;
    const int Inlet=Globe.ContainingCell({-RadiusM,-105.,FRedbankDust::NorthEdgeM});
    const int Outlet=Globe.ContainingCell({-RadiusM,-105.,SouthEdge});
    if (Inlet<0 || Outlet<0 || Inlet==Outlet) throw std::runtime_error("Expected distinct boundary cells");

    const double Area=Globe.AreaM2();
    long double AppliedKg=0.;
    double ImportedKg=0., ExportedKg=0., ReferenceKg=0.;
    TArray<double> State;
    for (int T=0; T<1080; T+=15)
    {
        const double NorthWind=Globe.Read(-FVector::XAxisVector).Wind.Z;
        const double OldInlet=Globe.Column(Inlet).AirDust;
        const double OldOutlet=Globe.Column(Outlet).AirDust;
        const auto Flux=Road.StepOpen(15.,T,NorthWind,OldInlet*Fraction,OldInlet*Area);
        ImportedKg+=Flux.ImportedKg;
        ExportedKg+=Flux.ExportedKg;
        // Resolve the time integral independently at 10 ms intervals with an effective
        // face width equal to the integral of the triangular 58 m road footprint.
        constexpr double Dt=.01;
        for (int Sub=0; Sub<1500; ++Sub)
            ReferenceKg+=29.*OldInlet*Reference*Dt*(-FRedbankDust::CrosswindMS(T+(Sub+.5)*Dt,NorthWind));

        State.Reset();
        Globe.Pack(State);
        constexpr int AirDustOffset=7;
        State[Inlet*FGlobe::ValuesPerColumn+AirDustOffset]-=Flux.ImportedKg/Area;
        State[Outlet*FGlobe::ValuesPerColumn+AirDustOffset]+=Flux.ExportedKg/Area;
        if (!FGlobe::ValidData(State,Rings)) throw std::runtime_error("Negative donor");
        Globe.Unpack(State);
        // Differences of the actual committed doubles recover both rounded transfers.
        AppliedKg+=((static_cast<long double>(Globe.Column(Inlet).AirDust)-OldInlet)+
            (static_cast<long double>(Globe.Column(Outlet).AirDust)-OldOutlet))*Area;
        Globe.Step(15.,SunAt(Ferrum,T+7.5,FVector::XAxisVector));
    }
    const double RelativeError=std::abs(ImportedKg/ReferenceKg-1.);
    const long double Residual=AppliedKg+Road.MassKg()-320.;
    if (!(ImportedKg>0. && ExportedKg>0. && RelativeError<1.e-6 && std::abs(Residual)<2.e-6))
        throw std::runtime_error("Ferrum ingress or combined inventory check");
    std::printf("%d,%.8g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10Lg\n",
        Rings,FloorM,ParentH,Fraction,std::abs(Fraction/Reference-1.),ImportedKg,
        ExportedKg,RelativeError,Residual);
    return ImportedKg;
}
}

int main(int argc,char** argv)
{
    CheckVerticalLimits();
    const char* Header="rings,inlet_datum_altitude_m,parent_dust_scale_m,captured_fraction,vertical_relative_error,"
        "imported_kg,exported_kg,ingress_relative_error,exchange_residual_kg";
    if (argc==2 && std::string_view(argv[1])=="terrain")
    {
        const double ParentH=SurveyAtmosphere::DustToGasScaleHeight *
            SurveyAtmosphere::Sample(SurveyAtmosphere::GetPlanet(1),0.,0.).ScaleHeightM;
        // Compare independent midpoint quadratures across the entire north face.
        const auto Coarse=RedbankTerrain::SampleFace(232,ParentH);
        const auto Fine=RedbankTerrain::SampleFace(928,ParentH);
        const double Refinement=std::abs(Fine.EquivalentM-Coarse.EquivalentM);
        if (!(Refinement<.001 && Fine.MaxGroundErrorM<.0001 && Fine.MaximumM>Fine.MinimumM &&
              Fine.MinimumM<Fine.EquivalentM && Fine.EquivalentM<=Fine.MeanM && Fine.MeanM<Fine.MaximumM))
            throw std::runtime_error("Terrain capture integral or elevation bounds");
        std::printf("quadrature_points,sampled_min_m,sampled_max_m,width_weighted_mean_m,"
            "effective_altitude_refinement_m,max_placed_ground_error_m,%s\n",Header);
        for (int Rings : {6,12,24})
        {
            std::printf("928,%.10g,%.10g,%.10g,%.10g,%.10g,",Fine.MinimumM,Fine.MaximumM,
                Fine.MeanM,Refinement,Fine.MaxGroundErrorM);
            Run(Rings,Fine.EquivalentM);
        }
        return 0;
    }
    if (argc!=1) throw std::runtime_error("Expected optional terrain scenario");
    std::puts(Header);
    for (int Rings : {6,12,24})
    {
        const double DatumKg=Run(Rings,0.);
        const double RaisedKg=Run(Rings,15.);
        if (!(RaisedKg<DatumKg)) throw std::runtime_error("Elevation response");
    }
}
