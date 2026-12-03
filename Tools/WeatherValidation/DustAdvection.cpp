// Move a compact suspended-mass field through one exact solid-body revolution.
#include "SurveyWeather.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace
{
using namespace SurveyWeather;
constexpr double Pi = UE_DOUBLE_PI;
constexpr double WindMS = 60.;
constexpr double BellPeakKgM2 = .001;
const FVector Start = -FVector::XAxisVector;

struct FRoute
{
    const char* Name;
    FVector Axis;
};

// Midpoint quadrature in longitude and z = sin(latitude) averages over physical area.
// Both cap means are zero: the initial 30-degree bell lies entirely in equatorial rings.
double InitialColumn(int Cell, int Rings)
{
    const int Sectors = 2*Rings, Count = Rings*Sectors+2;
    if (Cell==0 || Cell==Count-1) return 0.;
    const double CapDz = 2./Count, RingDz = Sectors*CapDz, Width = 2.*Pi/Sectors;
    const double Bottom = -1.+CapDz+((Cell-1)/Sectors)*RingDz;
    const double West = ((Cell-1)%Sectors-.5)*Width;
    constexpr int Samples = 32;
    double Sum = 0.;
    for (int J=0; J<Samples; ++J)
    {
        const double Z = Bottom+(J+.5)*RingDz/Samples;
        const double Horizontal = std::sqrt(1.-Z*Z);
        for (int K=0; K<Samples; ++K)
        {
            const double Longitude = West+(K+.5)*Width/Samples;
            const double Angle = std::acos(std::clamp(-Horizontal*std::cos(Longitude), -1., 1.));
            if (Angle<Pi/6.) Sum += .5*(1.+std::cos(6.*Angle));
        }
    }
    return BellPeakKgM2*Sum/(Samples*Samples);
}

struct FResult
{
    double PeakRetention, RelativeL1;
};

FResult Trial(const FRoute& Route, int Rings, EDustAdvection Method)
{
    FGlobe Globe;
    Globe.Initialize(0, Rings, 0., false, EFaceWind::IntegratedRotation, Method);
    const int Count = Globe.CellCount();
    const double RadiusM = 1000.*SurveyAtmosphere::GetPlanet(0).RadiusKm;
    const double Period = 2.*Pi*RadiusM/WindMS;
    const int Steps = 4*int(std::ceil(Period/(4.*Globe.MaxStepSeconds())));
    const double Dt = Period/Steps;
    std::vector<double> Initial(Count);
    std::vector<FVector> Winds(Count);
    TArray<double> State;
    Globe.Pack(State);
    long double InitialSum = 0.;
    double InitialMax = 0.;
    for (int I=0; I<Count; ++I)
    {
        Winds[I] = WindMS*FVector::CrossProduct(Route.Axis, Globe.Normal(I));
        Initial[I] = InitialColumn(I,Rings);
        State[I*FGlobe::ValuesPerColumn+7] = Initial[I];
        InitialSum += Initial[I];
        InitialMax = std::max(InitialMax, Initial[I]);
    }
    Globe.Unpack(State);
    // Integral of (1+cos(6 theta))/2 on the cap divided by the full spherical area.
    const double CosEdge = std::cos(Pi/6.);
    const double ExactMean = BellPeakKgM2*.25*(1.-CosEdge-(1.+CosEdge)/35.);
    if (std::abs(InitialSum/(Count*ExactMean)-1.)>2.e-4)
        throw std::runtime_error("Bell cell averages disagree with the analytic spherical mass");

    double MinObserved = InitialMax, MaxObserved = InitialMax, MaxDrift = 0., QuarterError = 0.;
    for (int Step=1; Step<=Steps; ++Step)
    {
        State.Reset();
        Globe.Pack(State);
        for (int I=0; I<Count; ++I)
        {
            const int Offset = I*FGlobe::ValuesPerColumn;
            State[Offset+9] = Winds[I].X;
            State[Offset+10] = Winds[I].Y;
            State[Offset+11] = Winds[I].Z;
        }
        Globe.Unpack(State);
        Globe.Step(Dt, FVector::XAxisVector);
        long double Sum = 0.;
        FVector Moment = FVector::ZeroVector;
        for (int I=0; I<Count; ++I)
        {
            const double Q = Globe.Column(I).AirDust;
            if (!std::isfinite(Q)) throw std::runtime_error("Non-finite suspended mass");
            MinObserved = std::min(MinObserved,Q);
            MaxObserved = std::max(MaxObserved,Q);
            Sum += Q;
            if (Step==Steps/4) Moment += Q*Globe.Normal(I);
        }
        MaxDrift = std::max(MaxDrift,double(std::abs(Sum/InitialSum-1.)));
        if (Step==Steps/4)
        {
            const FVector Expected = FVector::CrossProduct(Route.Axis, Start);
            if (Moment.Size()<=.01*double(InitialSum)) throw std::runtime_error("Indeterminate centroid");
            QuarterError = 180./Pi*std::atan2(FVector::CrossProduct(Expected,Moment).Size(), Expected.Dot(Moment));
        }
    }

    long double ErrorSum = 0.;
    double FinalMax = 0.;
    for (int I=0; I<Count; ++I)
    {
        const double Q = Globe.Column(I).AirDust;
        ErrorSum += std::abs(Q-Initial[I]);
        FinalMax = std::max(FinalMax,Q);
    }
    const FResult Result{FinalMax/InitialMax, double(ErrorSum/InitialSum)};
    const double MaxExcess = MaxObserved-InitialMax;
    std::printf("%s,%d,%s,%d,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g,%.10g\n",
        Route.Name,Rings,Method==EDustAdvection::DonorCell?"donor":"flux_corrected",Steps,Dt,
        MinObserved,MaxExcess,MaxDrift,QuarterError,Result.PeakRetention,Result.RelativeL1);
    if (MinObserved<0. || MaxExcess>1.e-12*InitialMax || MaxDrift>1.e-11)
        throw std::runtime_error("Non-negative mass, discrete maximum or inventory check failed");
    if (QuarterError>20.) throw std::runtime_error("Plume centroid missed the forward quarter turn");
    return Result;
}
}

int main()
{
    std::puts("axis,rings,method,steps,dt_s,min_kg_m2,positive_overshoot_kg_m2,max_area_mass_relative_drift,quarter_centroid_error_deg,full_turn_peak_retention,full_turn_relative_L1");
    for (const FRoute Route : {FRoute{"z",{0.,0.,1.}}, FRoute{"y",{0.,1.,0.}}, FRoute{"oblique",{0.,.6,.8}}})
    {
        for (int Rings : {6,12,24})
        {
            const FResult Donor = Trial(Route,Rings,EDustAdvection::DonorCell);
            const FResult Corrected = Trial(Route,Rings,EDustAdvection::FluxCorrected);
            if (Corrected.PeakRetention<=1.2*Donor.PeakRetention || Corrected.RelativeL1>=.98*Donor.RelativeL1)
                throw std::runtime_error("Correction lost its compact-plume shape improvement");
        }
    }
}
