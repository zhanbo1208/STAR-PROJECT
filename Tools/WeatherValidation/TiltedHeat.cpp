// Prescribed solid rotation of a temperature dipole above an isothermal surface.
// The production kernel advances air enthalpy, gas mass and sensible heat exchange.
#include "SurveyWeather.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace
{
using namespace SurveyWeather;
constexpr int Body = 0;
constexpr double GroundK = 280.;
constexpr double AmplitudeK = 8.;
constexpr double WindMS = 60.;
const FVector Axis{.8, .6, 0.};
const FVector InitialDipole{-.6, .8, 0.};

FVector MeanNormal(int Cell, int Rings)
{
    const int Sectors = 2*Rings, Count = Rings*Sectors+2;
    const double CapHeight = 2./Count;
    if (Cell==0 || Cell==Count-1)
        return FVector::ZAxisVector*((Cell==0 ? -1. : 1.)*(1.-.5*CapHeight));
    const int Row = (Cell-1)/Sectors, Sector = (Cell-1)%Sectors;
    const double South = -1.+CapHeight*(1.+Row*Sectors);
    const double North = South+CapHeight*Sectors;
    const auto Integral = [](double Z){ return .5*(Z*std::sqrt(1.-Z*Z)+std::asin(Z)); };
    const double HalfWidth = UE_DOUBLE_PI/Sectors;
    const double Horizontal = (Integral(North)-Integral(South))/(North-South)*std::sin(HalfWidth)/HalfWidth;
    return {Horizontal*std::cos(2.*Sector*HalfWidth),Horizontal*std::sin(2.*Sector*HalfWidth),.5*(South+North)};
}

struct FResult
{
    std::vector<double> Temperature;
    double RmsK = 0.;
};

FResult Run(int Rings, EFaceWind Rule, int Steps, double Speed = WindMS)
{
    FGlobe Globe;
    Globe.Initialize(Body,Rings,0.,false,Rule);
    const int Cells = Globe.CellCount();
    const double Radius = SurveyAtmosphere::GetPlanet(Body).RadiusKm*1000.;
    const double End = (2.*UE_DOUBLE_PI/3.)*Radius/WindMS;
    const double Angle = End*Speed/Radius;
    const double Dt = End/Steps;
    if (Dt>Globe.MaxStepSeconds()) throw std::runtime_error("Unprescribed wind substep");

    // Uniform initial column mass and composition, retaining the Meridian gas mixture.
    FColumn Gas{};
    for (int I=0; I<Cells; ++I)
    {
        const auto& Original=Globe.Column(I);
        Gas.Nitrogen+=Original.Nitrogen/Cells;
        Gas.CarbonDioxide+=Original.CarbonDioxide/Cells;
        Gas.Inert+=Original.Inert/Cells;
    }
    const double Capacity = Gas.HeatCapacity();
    TArray<double> State;
    Globe.Pack(State);
    std::vector<FVector> Wind(Cells), Means(Cells);
    for (int I=0; I<Cells; ++I)
    {
        Wind[I] = Speed*FVector::CrossProduct(Axis,Globe.Normal(I));
        Means[I] = MeanNormal(I,Rings);
        const int J=FGlobe::ValuesPerColumn*I;
        State[J]=Gas.Nitrogen;
        State[J+1]=Gas.CarbonDioxide;
        State[J+2]=Gas.Inert;
        State[J+6]=Capacity*(GroundK+AmplitudeK*InitialDipole.Dot(Means[I]));
    }
    for (int Step=0; Step<Steps; ++Step)
    {
        for (int I=0; I<Cells; ++I)
        {
            const int J=FGlobe::ValuesPerColumn*I;
            State[J+5]=GroundK;
            State[J+9]=Wind[I].X;
            State[J+10]=Wind[I].Y;
            State[J+11]=Wind[I].Z;
        }
        Globe.Unpack(State);
        Globe.Step(Dt,FVector::XAxisVector);
        State.Reset();
        Globe.Pack(State);
    }

    // Rigid rotation and a linear air-to-ground heat flux admit an exact solution.
    const FVector FinalDipole = std::cos(Angle)*InitialDipole+std::sin(Angle)*FVector::ZAxisVector;
    const double FinalAmplitude = AmplitudeK*std::exp(-2.8*End/Capacity);
    const double EulerAmplitude = AmplitudeK*std::exp(Steps*std::log1p(-2.8*Dt/Capacity));
    double SumSquared=0., PolarSquared=0., MaxError=0., MassError=0.;
    int PolarCount=0;
    FVector Projection{}, NormSquared{};
    FResult Result;
    for (int I=0; I<Cells; ++I)
    {
        const FColumn& Column=Globe.Column(I);
        const double T=Column.AirK();
        if (!(T>=GroundK-AmplitudeK && T<=GroundK+AmplitudeK))
            throw std::runtime_error("Temperature bounds");
        if (Speed==0. && std::abs(T-GroundK-EulerAmplitude*InitialDipole.Dot(Means[I]))>2.e-9)
            throw std::runtime_error("Stationary sensible-heat relaxation");
        const double Error = T-(GroundK+FinalAmplitude*FinalDipole.Dot(Means[I]));
        SumSquared+=Error*Error;
        MaxError=std::max(MaxError,std::abs(Error));
        MassError=std::max(MassError,std::abs(Column.Gas()/Gas.Gas()-1.));
        if (std::abs(Globe.Normal(I).Z)>=.75)
        {
            PolarSquared+=Error*Error;
            ++PolarCount;
        }
        // The three coordinate dipoles are orthogonal on this symmetric grid.
        const auto& M = Means[I];
        Projection += (T-GroundK)*M;
        NormSquared += FVector{M.X*M.X, M.Y*M.Y, M.Z*M.Z};
        Result.Temperature.push_back(T);
    }
    Result.RmsK=std::sqrt(SumSquared/Cells);
    if (Rule==EFaceWind::IntegratedRotation && MassError>1.e-11)
        throw std::runtime_error("Integrated rigid-flow mass uniformity");
    const FVector Fitted{Projection.X/NormSquared.X,Projection.Y/NormSquared.Y,Projection.Z/NormSquared.Z};
    const double LagDegrees = (Angle-std::atan2(Fitted.Z, Fitted.Dot(InitialDipole)))*180./UE_DOUBLE_PI;
    std::printf("%d,%s,%.0f,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g",
        Rings,Rule==EFaceWind::IntegratedRotation?"integrated":"centre",Speed,Steps,Dt,End,FinalAmplitude,
        Result.RmsK,std::sqrt(PolarSquared/PolarCount),MaxError,MassError,Fitted.Size(),LagDegrees);
    return Result;
}

double Distance(const FResult& A, const FResult& B)
{
    double Sum=0.;
    for (size_t I=0; I<A.Temperature.size(); ++I)
        Sum+=std::pow(A.Temperature[I]-B.Temperature[I],2);
    return std::sqrt(Sum/A.Temperature.size());
}
}

int main()
{
    std::puts("rings,face_rule,wind_m_s,steps,dt_s,duration_s,analytic_amplitude_K,rms_K,polar_rms_K,max_abs_K,max_relative_column_mass_anomaly,fitted_amplitude_K,phase_lag_deg,step_halving_rms_difference_K");
    Run(12,EFaceWind::CentreAverage,2048,0.);
    std::puts(",");
    for (const auto Rule : {EFaceWind::CentreAverage,EFaceWind::IntegratedRotation})
    {
        double PreviousRms=8.;
        for (int Rings : {6,12,24})
        {
            auto Coarse=Run(Rings,Rule,2048);
            std::puts(",");
            if (Coarse.RmsK>=PreviousRms*.85) throw std::runtime_error("Spatial refinement");
            if (Rings==24 && Coarse.RmsK>.8) throw std::runtime_error("Tilted wave RMS");
            PreviousRms=Coarse.RmsK;
            if (Rings==12)
            {
                auto Medium=Run(Rings,Rule,4096);
                const double First=Distance(Coarse,Medium);
                std::printf(",%.9g\n",First);
                auto Fine=Run(Rings,Rule,8192);
                const double Second=Distance(Medium,Fine);
                std::printf(",%.9g\n",Second);
                if (!(Second>1.e-9 && First/Second>1.9 && First/Second<2.1))
                    throw std::runtime_error("Temporal self-convergence");
            }
        }
    }
}
