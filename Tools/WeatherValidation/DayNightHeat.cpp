// Compare advective boundary flux with night-side thermal storage and radiation.
// Only the default centre-average wind rule is audited.
#include "ThermalStorage.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using namespace SurveyWeather;
struct Face
{
    int A, B;
    FVector Normal;
    double LengthPerArea;
};

std::vector<Face> GridFaces(const FGlobe& Globe, int Rings, double Radius)
{
    const int Cells = Globe.CellCount(), Sectors = 2*Rings;
    std::vector<Face> Faces;
    auto Add = [&](int A, int B, double Length)
    {
        Faces.push_back({A,B,(Globe.Normal(B)-Globe.Normal(A)).GetSafeNormal(),Length/Globe.AreaM2()});
    };
    const double Width = 2.*UE_DOUBLE_PI/Sectors;
    for (int Row=0; Row<Rings; ++Row)
    {
        const double South = -1.+2.*(1+Row*Sectors)/Cells;
        const double North = -1.+2.*(1+(Row+1)*Sectors)/Cells;
        const int First = 1+Row*Sectors;
        for (int S=0; S<Sectors; ++S)
        {
            const int I = First+S;
            Add(I,First+(S+1)%Sectors,Radius*(std::asin(North)-std::asin(South)));
            Add(I,Row+1==Rings ? Cells-1 : I+Sectors,Radius*Width*std::sqrt(1.-North*North));
            if (Row==0) Add(0,I,Radius*Width*std::sqrt(1.-South*South));
        }
    }
    return Faces;
}

long double Emission(long double K)
{
    return 5.670374419e-8L*K*K*K*K;
}

void Run(int Body, int Rings, int Rotations=1)
{
    FGlobe Globe;
    Globe.Initialize(Body,Rings);
    const auto& Planet = SurveyAtmosphere::GetPlanet(Body);
    const double Period = 3600.*Planet.RotationHours;
    const auto Faces = GridFaces(Globe,Rings,1000.*Planet.RadiusKm);
    const int Cells = Globe.CellCount();
    const FVector InitialSun = FVector{1.,.19,.08}.GetSafeNormal();
    std::vector<int> Night(Cells);
    std::vector<long double> DownIR(Cells);
    for (int I=0; I<Cells; ++I) DownIR[I] = .22L*Emission(Globe.Column(I).GroundK);

    for (int Rotation=1; Rotation<=Rotations; ++Rotation)
    {
        long double Into=0., Out=0., Budget=0., ReferenceTransport=0., MaxError=0.;
        for (double T=(Rotation-1)*Period; T<Rotation*Period;)
        {
            const double Dt = std::min({15.,Globe.MaxStepSeconds(),Rotation*Period-T});
            const FVector Sun = SunAt(Body,T+.5*Dt,InitialSun);
            long double Before=0., NetIR=0., Incoming=0., Outgoing=0.;
            for (int I=0; I<Cells; ++I)
            {
                Night[I] = Globe.Normal(I).Dot(Sun)<=0.;
                if (Night[I])
                {
                    Before += WeatherValidation::Storage(Globe.Column(I),Body);
                    NetIR += DownIR[I]-Emission(Globe.Column(I).GroundK);
                }
            }
            for (const auto& F : Faces)
            {
                if (Night[F.A]==Night[F.B]) continue;
                const auto& A = Globe.Column(F.A);
                const auto& B = Globe.Column(F.B);
                const double Speed = .5*(A.Wind+B.Wind).Dot(F.Normal);
                const double Heat = Speed>=0. ? A.AirHeat : B.AirHeat;
                const double SignedRate = (Night[F.B]-Night[F.A])*Speed*Heat*F.LengthPerArea;
                if (Rotations>1)
                {
                    const auto& Donor = Speed>=0. ? A : B;
                    ReferenceTransport += Dt*(Night[F.B]-Night[F.A])*Speed*F.LengthPerArea
                        *Donor.HeatCapacity()*Planet.SurfaceTemperatureK;
                }
                Incoming += std::max(0.,SignedRate);
                Outgoing += std::max(0.,-SignedRate);
            }
            Globe.Step(Dt,Sun);
            long double After=0.;
            // Freeze the same mask for both samples to exclude terminator motion.
            for (int I=0; I<Cells; ++I)
                if (Night[I]) After += WeatherValidation::Storage(Globe.Column(I),Body);
            const long double Inferred = After-Before-Dt*NetIR;
            const long double Error = std::abs(Inferred/Dt-(Incoming-Outgoing))/Cells;
            if (!std::isfinite(Error) || Error>1.e-6L) throw std::runtime_error("Night-side flux mismatch");
            MaxError = std::max(MaxError,Error);
            Into += Dt*Incoming;
            Out += Dt*Outgoing;
            Budget += Inferred;
            T += Dt;
        }
        const double Scale = Cells*Period;
        if (Rotations>1)
        {
            std::printf("%d,%.9Lg,%.9Lg,",Rotation,ReferenceTransport/Scale,(Into-Out-ReferenceTransport)/Scale);
        }
        std::printf("%d,%d,%.0f,%.9Lg,%.9Lg,%.9Lg,%.9Lg,%.6Lg\n",
            Body,Rings,Period,Into/Scale,Out/Scale,(Into-Out)/Scale,Budget/Scale,MaxError);
    }
}
}

int main(int argc,char** argv)
{
    const bool FerrumSeries = argc==2 && std::string_view(argv[1])=="ferrum-series";
    if (argc!=1 && !FerrumSeries) throw std::runtime_error("Expected ferrum-series or no argument");
    if (FerrumSeries) std::printf("rotation,reference_transport_W_m2,temperature_anomaly_transport_W_m2,");
    std::puts("body,rings,period_s,day_to_night_W_m2,night_to_day_W_m2,net_into_night_W_m2,storage_inferred_W_m2,max_step_mismatch_W_m2");
    if (FerrumSeries)
    {
        for (int Rings : {6,12,24}) Run(1,Rings,32);
        return 0;
    }
    for (int Body=0; Body<SurveyWeather::GlobeCount; ++Body)
        for (int Rings : {6,12,24}) Run(Body,Rings);
}
