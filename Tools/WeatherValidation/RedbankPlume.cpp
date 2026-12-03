// Use the expedition's production globe, local field and extinction sampler together.
#include "SurveyWeather.h"
#include "RedbankDust.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace
{
using namespace SurveyWeather;

// Midpoints in x and y integrate the piecewise linear hat functions exactly.
// One-metre horizontal spacing aligns with their breakpoints (including ghost bands).
double OpticalMassKg(const FRedbankDust& Dust)
{
    double Integral=0.;
    for (double E=76.5; E<134.; E+=1.)
        for (double N=-8.5; N<41.; N+=1.)
            for (double H=.125; H<45.; H+=.25)
                Integral+=.25*Dust.Extinction(E,N,H);
    return Integral/430.;
}

double Run(int StepsPerSecond)
{
    FGlobe Globe;
    Globe.Initialize(1);
    FRedbankDust Dust;
    Dust.Reset();
    const FVector Site=-FVector::XAxisVector;
    const FVector North=FVector::ZAxisVector;
    const FVector Sun=FVector{1.,.19,.08}.GetSafeNormal();
    const double Dt=1./StepsPerSecond;
    double MaxDrift=0., MaxOpticalError=0., PeakRoad=0., PairedGallery=0., RoadIntegral=0.;
    double Wind=Globe.Read(Site).Wind.Dot(North);
    for (int I=0; I<1080*StepsPerSecond; ++I)
    {
        Dust.Step(Dt,I*Dt,Wind);
        const int End=I+1;
        if (End%(15*StepsPerSecond)==0)
        {
            Globe.Step(15.,SunAt(1,End*Dt-7.5,Sun));
            Wind=Globe.Read(Site).Wind.Dot(North);
        }
        MaxDrift=std::max(MaxDrift,std::abs(Dust.MassKg()-320.));
        const double Road=Dust.Extinction(105.,14.,1.75);
        RoadIntegral+=Dt*Road;
        if (Road>PeakRoad)
        {
            PeakRoad=Road;
            PairedGallery=Dust.Extinction(105.,2.,1.75);
        }
        if (End%(108*StepsPerSecond)==40*StepsPerSecond)
        {
            TArray<double> State;
            Dust.Pack(State);
            if (!FRedbankDust::ValidData(State)) throw std::runtime_error("Invalid plume inventory");
            double Air=0.;
            for (int B=0; B<FRedbankDust::Bands; ++B) Air+=Dust.BandMass(B);
            const double Error=std::abs(OpticalMassKg(Dust)/Air-1.);
            if (!std::isfinite(Error)) throw std::runtime_error("Invalid optical mass");
            MaxOpticalError=std::max(MaxOpticalError,Error);
        }
    }
    if (!(MaxDrift<1.e-8 && MaxOpticalError<.0004 && PeakRoad>.065 && PairedGallery<.15*PeakRoad))
        throw std::runtime_error("Redbank mass, extinction or shelter check failed");
    std::printf("%.4f,%.9g,%.9g,%.9g,%.9g,%.9g\n",Dt,MaxDrift,MaxOpticalError,
        PeakRoad,PairedGallery,RoadIntegral/1080.);
    return RoadIntegral/1080.;
}
}

int main()
{
    std::puts("step_s,max_inventory_error_kg,max_optical_mass_relative_error,peak_road_per_m,paired_gallery_per_m,mean_road_per_m");
    double Previous=0., LastChange=0.;
    for (int Steps : {5,10,20,40})
    {
        const double Mean=Run(Steps), Change=std::abs(Mean-Previous);
        if (Steps>=20 && Change>=.75*LastChange) throw std::runtime_error("Road exposure refinement");
        Previous=Mean;
        LastChange=Change;
    }
}
