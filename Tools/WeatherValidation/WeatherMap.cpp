// Export equal-area samples at each planet's first completed rotation.
#include "SurveyWeather.h"
#include <cmath>
#include <iomanip>
#include <iostream>

int main()
{
    constexpr double Degrees = 180./UE_DOUBLE_PI;
    std::cout << "planet,elapsed_s,lon_deg,lat_deg,solar_cosine,ground_K,air_K,wind_east_ms,"
                 "wind_north_ms,airborne_dust_kg_m2,surface_pressure_Pa,green_extinction_per_km\n";
    std::cout << std::setprecision(12);
    for (int Body = 0; Body < SurveyWeather::GlobeCount; ++Body)
    {
        const auto& Profile=SurveyAtmosphere::GetPlanet(Body);
        SurveyWeather::FGlobe Globe;
        Globe.Initialize(Body);
        const FVector EpochSun=FVector(1.,.19,.08).GetSafeNormal();
        const double End=Profile.RotationHours*3600.;
        for (double T=0.; T<End; T+=15.)
            Globe.Step(15., SurveyWeather::SunAt(Body,T+7.5,EpochSun));
        for (int i=0; i<Globe.CellCount(); ++i)
        {
            const FVector N=Globe.Normal(i);
            const FVector East=SurveyWeather::EastAt(N), North=FVector::CrossProduct(N,East);
            const auto& Column=Globe.Column(i);
            const auto Air=Globe.Read(N);
            const auto Optics=SurveyAtmosphere::SampleOptics(Profile,0.,Air.DustDepth);
            std::cout << Body << ',' << End << ',' << std::atan2(N.Y,N.X)*Degrees << ','
                << std::asin(N.Z)*Degrees << ',' << EpochSun.Dot(N) << ',' << Column.GroundK << ','
                << Column.AirK() << ',' << Column.Wind.Dot(East) << ',' << Column.Wind.Dot(North)
                << ',' << Column.AirDust << ',' << Air.PressurePa << ',' << Optics.GreenExtinctionPerKm() << '\n';
        }
    }
}
