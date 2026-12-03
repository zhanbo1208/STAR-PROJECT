// Host-only interface to the unmodified Ferrum grid, Redbank road and authored inlet.
#include "FerrumSurface.h"
#include "RedbankTerrain.h"
#include "SurveyWeather.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>

FLinearColor FerrumSurface::Albedo(const FVector&)
{
    throw std::logic_error("The research query only samples geometry");
}

#if defined(_WIN32)
#define PROBE extern "C" __declspec(dllexport)
#else
#define PROBE extern "C" __attribute__((visibility("default")))
#endif

using namespace SurveyWeather;
namespace
{
struct FParent
{
    int Rings;
    FGlobe Globe;
    explicit FParent(int InRings): Rings(InRings) { Globe.Initialize(1,Rings); }
    int Count() const { return Globe.CellCount()*FGlobe::ValuesPerColumn; }
    bool Read(const double* P, int Count)
    {
        if (!P || Count!=this->Count()) return false;
        const TConstArrayView<double> Data(P,static_cast<size_t>(Count));
        if (!FGlobe::ValidData(Data,Rings)) return false;
        Globe.Unpack(Data);
        return true;
    }
    void Write(double* Out) const
    {
        TArray<double> Data;
        Globe.Pack(Data);
        std::copy(Data.begin(),Data.end(),Out);
    }
};
}

PROBE void* create_parent(int Rings)
{
    if (Rings<4 || Rings>24) return nullptr;
    try { return new FParent(Rings); } catch (...) { return nullptr; }
}
PROBE void destroy_parent(FParent* P) { delete P; }
PROBE int parent_size(FParent* P) { return P->Count(); }
PROBE int initial_state(FParent* P,double* State,double* Geometry,int* Faces)
{
    try
    {
        const auto& Planet=SurveyAtmosphere::GetPlanet(1);
        const double Radius=1000.*Planet.RadiusKm;
        const double H=SurveyAtmosphere::DustToGasScaleHeight*SurveyAtmosphere::Sample(Planet,0.,0.).ScaleHeightM;
        const auto Terrain=RedbankTerrain::SampleFace(928,H);
        const double South=FRedbankDust::NorthEdgeM-FRedbankDust::Bands*FRedbankDust::WidthM;
        Faces[0]=P->Globe.ContainingCell({-Radius,-105.,FRedbankDust::NorthEdgeM});
        Faces[1]=P->Globe.ContainingCell({-Radius,-105.,South});
        Geometry[0]=P->Globe.AreaM2();
        Geometry[1]=FRedbankDust::InletCaptureFraction(Terrain.EquivalentM,H);
        Geometry[2]=Terrain.EquivalentM;
        Geometry[3]=H;
        P->Write(State);
        return Faces[0]>=0 && Faces[1]>=0;
    }
    catch (...) { return 0; }
}
// Project the game terrain into Redbank's rigid tangent frame and measure its slope.
PROBE int local_sun(double IntervalM,double Phase,double* Samples)
{
    if (!(IntervalM>0. && IntervalM<=5. && Phase>=0. && Phase<=1.)) return 0;
    const auto Body=RedbankTerrain::FSiteFrame::Body;
    const FVector Up=SurveySystem::DefaultLandingDirection(Body);
    const FVector East=FVector::CrossProduct(FVector::ZAxisVector,Up).GetSafeNormal();
    const FVector North=FVector::CrossProduct(Up,East);
    const FVector Origin=SurveySystem::WorldCm(Body,Up*SurveyTerrain::GroundRadius(Up,Body));
    const auto Height=[&](double E,double N)
    {
        const FVector Tangent=Origin+100.*(E*East+N*North);
        return .01*(SurveyTerrain::GroundPointWorldCm(Body,Tangent)-Origin).Dot(Up);
    };
    constexpr double E=105., N=FRedbankDust::NorthEdgeM;
    const double EastSlope=(Height(E+IntervalM,N)-Height(E-IntervalM,N))/(2.*IntervalM);
    const double NorthSlope=(Height(E,N+IntervalM)-Height(E,N-IntervalM))/(2.*IntervalM);
    const auto Sun=SunAt(1,Phase*3600.*SurveyAtmosphere::GetPlanet(1).RotationHours,FVector::XAxisVector);
    const auto Incidence=[&](const FVector& Normal)
    {
        return Up.Dot(Sun)>0. ? std::max(0.,Normal.GetSafeNormal().Dot(Sun)) : 0.;
    };
    Samples[0]=EastSlope;
    Samples[1]=NorthSlope;
    Samples[2]=Incidence(Up);
    Samples[3]=Incidence(Up-EastSlope*East-NorthSlope*North);
    Samples[4]=Incidence(Up-.25*East); // synthetic E/W slopes, same site and horizon
    Samples[5]=Incidence(Up+.25*East);
    return 1;
}
PROBE int parent_read(FParent* P,const double* State,int Count,double* Wind)
{
    if (!P->Read(State,Count)) return 0;
    *Wind=P->Globe.Read(-FVector::XAxisVector).Wind.Z;
    return std::isfinite(*Wind);
}
PROBE int parent_step(FParent* P,double* State,int Count,double Start)
{
    if (!P->Read(State,Count)) return 0;
    P->Globe.Step(15.,SunAt(1,Start+7.5,FVector::XAxisVector));
    P->Write(State);
    return FGlobe::ValidData(TConstArrayView<double>(State,static_cast<size_t>(Count)),P->Rings);
}
PROBE int road_step(double* State,int Count,double Imported,double Exported,double Start,
                    double Wind,double CapturedColumn,double Available,double* Fluxes)
{
    FRedbankDust Road;
    if (Count!=FRedbankDust::PackedCount ||
        !Road.UnpackOpen(TConstArrayView<double>(State,static_cast<size_t>(Count)),{Imported,Exported})) return 0;
    const auto Flux=Road.StepOpen(15.,Start,Wind,CapturedColumn,Available);
    Fluxes[0]=Flux.ImportedKg;
    Fluxes[1]=Flux.ExportedKg;
    TArray<double> Out;
    Road.Pack(Out);
    std::copy(Out.begin(),Out.end(),State);
    return 1;
}
