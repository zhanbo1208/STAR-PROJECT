// Couple the two Redbank boundary faces to their respective Ferrum control volumes.
#include "RedbankDust.h"
#include "SurveyWeather.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <limits>
#include <string>
#include <stdexcept>

using namespace SurveyWeather;
namespace
{
// Same-host numerical checkpoint fixture. The game keeps its closed-stock journal.
void Save(const std::string& Path,int T,double Fraction,const FGlobe& Globe,const FRedbankDust& Dust,
    double Imported,double Exported)
{
    std::ofstream File(Path);
    File.exceptions(std::ios::failbit|std::ios::badbit);
    File<<std::setprecision(std::numeric_limits<double>::max_digits10)
        <<"RedbankReplay1 "<<Fraction<<' '<<T<<' '<<Imported<<' '<<Exported<<'\n';
    TArray<double> State;
    Globe.Pack(State);
    Dust.Pack(State);
    for (double V:State) File<<V<<'\n';
    File.close();
}

void Run(int Rings, double AccessibleFraction,const std::string& Mode={},const std::string& Prefix={})
{
    FGlobe Globe;
    Globe.Initialize(1,Rings);
    FRedbankDust Dust;
    Dust.Reset();
    const FVector Site=-FVector::XAxisVector;
    const double Radius=1000.*SurveyAtmosphere::GetPlanet(1).RadiusKm;
    // The authored district has east along -Y and north along +Z at the -X landing site.
    // For this small footprint latitude and longitude are monotone along each edge.
    auto EdgeCell=[&](double North)
    {
        const int West=Globe.ContainingCell(FVector{-Radius,-76.,North});
        const int East=Globe.ContainingCell(FVector{-Radius,-134.,North});
        if (West<0 || East!=West) throw std::runtime_error("Split edge needs fractional weights");
        return West;
    };
    const int Inlet=EdgeCell(FRedbankDust::NorthEdgeM);
    const int Outlet=EdgeCell(FRedbankDust::NorthEdgeM-FRedbankDust::Bands*FRedbankDust::WidthM);
    if ((Inlet==Outlet)!=(Rings%2==1)) throw std::runtime_error("Redbank equator geometry");
    for (int I=0; I<Globe.CellCount(); ++I)
        if (Globe.ContainingCell(Globe.Normal(I))!=I) throw std::runtime_error("Cell centre ownership");
    const double Area=Globe.AreaM2();
    const int InletOffset=FGlobe::ValuesPerColumn*Inlet+7, OutletOffset=FGlobe::ValuesPerColumn*Outlet+7;
    TArray<double> Packed;
    double Imported=0.,Exported=0.,MaxLocalError=0.;
    long double AppliedParentKg=0.;
    int Start=0;
    if (Mode=="resume")
    {
        std::ifstream File(Prefix+".checkpoint");
        std::string Tag;
        double Fraction;
        if (!(File>>Tag>>Fraction>>Start>>Imported>>Exported) || Tag!="RedbankReplay1" ||
            Fraction!=AccessibleFraction || Start!=555)
            throw std::runtime_error("Invalid checkpoint header");
        TArray<double> Local;
        Packed.SetNum(Globe.CellCount()*FGlobe::ValuesPerColumn);
        Local.SetNum(FRedbankDust::PackedCount);
        for (auto* Array : {&Packed,&Local})
            for (auto& V:*Array) if (!(File>>V)) throw std::runtime_error("Truncated checkpoint");
        std::string Extra;
        if (File>>Extra || !FGlobe::ValidData(Packed,Rings) || !Dust.UnpackOpen(Local,{Imported,Exported}))
            throw std::runtime_error("Invalid coupled checkpoint");
        TArray<double> Original;
        Dust.Pack(Original);
        if (Dust.Unpack(Local) || Dust.UnpackOpen(Local,{Imported+1.,Exported}) ||
            Dust.UnpackOpen(Local,{-1.,Exported}) ||
            Dust.UnpackOpen(Local,{Imported,std::numeric_limits<double>::infinity()}))
            throw std::runtime_error("Invalid inventory accepted");
        Local[2]=-1.;
        if (Dust.UnpackOpen(Local,{Imported,Exported})) throw std::runtime_error("Negative band accepted");
        TArray<double> AfterRejection;
        Dust.Pack(AfterRejection);
        if (Original!=AfterRejection) throw std::runtime_error("Rejected input changed mine");
        Globe.Unpack(Packed);
        // Only post-restore exchange is measured by the cell-change ledger below.
    }
    const double StartingMass=Dust.MassKg();
    for (int T=Start; T<1080; T+=15)
    {
        const double Before=Dust.MassKg();
        const double Column=Globe.Column(Inlet).AirDust;
        const double Wind=Globe.Read(Site).Wind.Z;
        // Prescribe a fraction of the column accessible to the shallow road layer.
        const auto Flux=Dust.StepOpen(15.,T,Wind,AccessibleFraction*Column,Column*Area);
        Imported+=Flux.ImportedKg;
        Exported+=Flux.ExportedKg;
        MaxLocalError=std::max(MaxLocalError,std::abs(Dust.MassKg()-Before-Flux.ImportedKg+Flux.ExportedKg));
        Packed.Reset();
        Globe.Pack(Packed);
        const double OldOutlet=Globe.Column(Outlet).AirDust;
        Packed[InletOffset]-=Flux.ImportedKg/Area;
        Packed[OutletOffset]+=Flux.ExportedKg/Area;
        if (!FGlobe::ValidData(Packed,Rings)) throw std::runtime_error("Invalid parent after exchange");
        Globe.Unpack(Packed);
        const long double InletChange=(static_cast<long double>(Globe.Column(Inlet).AirDust)-Column)*Area;
        AppliedParentKg+=InletChange;
        if (Inlet!=Outlet)
        {
            const long double OutletChange=(static_cast<long double>(Globe.Column(Outlet).AirDust)-OldOutlet)*Area;
            if (std::abs(InletChange+Flux.ImportedKg)>1.e-6 || std::abs(OutletChange-Flux.ExportedKg)>1.e-6)
                throw std::runtime_error("Flux booked to wrong boundary cell");
            AppliedParentKg+=OutletChange;
        }
        Globe.Step(15.,SunAt(1,T+7.5,FVector::XAxisVector));
        if (Mode=="write" && T+15==555)
            Save(Prefix+".checkpoint",T+15,AccessibleFraction,Globe,Dust,Imported,Exported);
    }
    if (!Mode.empty())
        Save(Prefix+"."+Mode,1080,AccessibleFraction,Globe,Dust,Imported,Exported);
    const long double Residual=AppliedParentKg+Dust.MassKg()-StartingMass;
    if (!(MaxLocalError<1.e-9 && std::abs(Residual)<1.e-5 && Exported>0. && (AccessibleFraction>0. ? Imported>0. : Imported==0.)
        && (AccessibleFraction==1. ? AppliedParentKg<0. : AppliedParentKg>0.)))
        throw std::runtime_error("Dust exchange ledger");
    std::printf("%d,%d,%d,%.2f,%.10g,%.10g,%.10Lg,%.10g,%.10Lg\n",
        Rings,Inlet,Outlet,AccessibleFraction,Imported,Exported,AppliedParentKg,MaxLocalError,Residual);
}
}
int main(int argc,char** argv)
{
    if (argc==4)
    {
        const std::string Mode=argv[1], Case=argv[2];
        if ((Mode!="write" && Mode!="resume") || (Case!="gain" && Case!="loss"))
            throw std::runtime_error("Expected write/resume and gain/loss");
        Run(12,Case=="gain"?1.:.01,Mode,argv[3]);
        return 0;
    }
    if (argc!=1) throw std::runtime_error("Unexpected replay arguments");
    FRedbankDust Empty;
    Empty.Reset();
    const auto Limited=Empty.StepOpen(.2,0.,0.,1.,.001);
    if (Limited.ImportedKg!=.001 || Limited.ExportedKg!=0. || std::abs(Empty.MassKg()-320.001)>1.e-10)
        throw std::runtime_error("Available parent mass cap");
    std::puts("rings,inlet_cell,outlet_cell,accessible_column_fraction,imported_kg,exported_kg,applied_parent_change_kg,max_local_residual_kg,cumulative_exchange_residual_kg");
    for (int Rings : {6,11,12,24})
        for (double AccessibleFraction : {0.,.01,1.}) Run(Rings,AccessibleFraction);
}
