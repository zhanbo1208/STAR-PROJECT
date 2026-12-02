// Optional open boundary. Couple an expedition Ferrum column to the mine once per climate tick.
#include "RedbankDust.h"
#include "SurveyWeather.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace SurveyWeather;
namespace
{
void Run(int Rings, double AccessibleFraction)
{
    FGlobe Globe;
    Globe.Initialize(1,Rings);
    FRedbankDust Dust;
    Dust.Reset();
    const FVector Site=-FVector::XAxisVector;
    int Parent=0;
    for (int I=1; I<Globe.CellCount(); ++I)
        if (Globe.Normal(I).Dot(Site)>Globe.Normal(Parent).Dot(Site)) Parent=I;
    const double Area=Globe.AreaM2();
    const int Offset=FGlobe::ValuesPerColumn*Parent+7;
    TArray<double> Packed;
    double Imported=0.,Exported=0.,MaxLocalError=0.;
    long double AppliedParentKg=0.;
    for (int T=0; T<1080; T+=15)
    {
        const double Before=Dust.MassKg();
        const double Column=Globe.Column(Parent).AirDust;
        const double Wind=Globe.Read(Site).Wind.Z;
        // Prescribe a fraction of the column accessible to the shallow road layer.
        const auto Flux=Dust.StepOpen(15.,T,Wind,AccessibleFraction*Column,Column*Area);
        Imported+=Flux.ImportedKg;
        Exported+=Flux.ExportedKg;
        MaxLocalError=std::max(MaxLocalError,std::abs(Dust.MassKg()-Before-Flux.ImportedKg+Flux.ExportedKg));
        Packed.Reset();
        Globe.Pack(Packed);
        Packed[Offset]+=(Flux.ExportedKg-Flux.ImportedKg)/Area;
        if (!FGlobe::ValidData(Packed,Rings)) throw std::runtime_error("Invalid parent after exchange");
        Globe.Unpack(Packed);
        AppliedParentKg+=(static_cast<long double>(Globe.Column(Parent).AirDust)-Column)*Area;
        Globe.Step(15.,SunAt(1,T+7.5,FVector::XAxisVector));
    }
    const long double Residual=AppliedParentKg+Dust.MassKg()-320.;
    if (!(MaxLocalError<1.e-9 && std::abs(Residual)<1.e-5 && Exported>0. && (AccessibleFraction>0. ? Imported>0. : Imported==0.)
        && (AccessibleFraction==1. ? AppliedParentKg<0. : AppliedParentKg>0.)))
        throw std::runtime_error("Dust exchange ledger");
    std::printf("%d,%.2f,%.10g,%.10g,%.10Lg,%.10g,%.10Lg\n",
        Rings,AccessibleFraction,Imported,Exported,AppliedParentKg,MaxLocalError,Residual);
}
}
int main()
{
    FRedbankDust Empty;
    Empty.Reset();
    const auto Limited=Empty.StepOpen(.2,0.,0.,1.,.001);
    if (Limited.ImportedKg!=.001 || Limited.ExportedKg!=0. || std::abs(Empty.MassKg()-320.001)>1.e-10)
        throw std::runtime_error("Available parent mass cap");
    std::puts("rings,accessible_column_fraction,imported_kg,exported_kg,applied_parent_change_kg,max_local_residual_kg,cumulative_exchange_residual_kg");
    for (int Rings : {6,12,24})
        for (double AccessibleFraction : {0.,.01,1.}) Run(Rings,AccessibleFraction);
}
