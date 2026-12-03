// Emit cell-centre snapshots of the same FGlobe used by the Unreal subsystem.
#include "SurveyWeather.h"
#include <charconv>
#include <iomanip>
#include <iostream>
#include <string_view>

int main(int argc, char** argv)
{
    using namespace SurveyWeather;
    int rings = 6;
    if (argc == 2)
    {
        const std::string_view value(argv[1]);
        const auto result = std::from_chars(value.data(), value.data()+value.size(), rings);
        if (result.ec != std::errc{} || result.ptr != value.end()) return 2;
    }
    if (argc > 2 || (rings != 6 && rings != 12 && rings != 24)) return 2;
    const FVector epoch = FVector(1., .19, .08).GetSafeNormal();
    std::cout << std::setprecision(10) << "{\"schema\":\"star.weather-atlas/1\",\"configuration\":\"reference-donor-15s\",\"rings\":" << rings
        << ",\"fields\":[\"ground_K\",\"air_K\",\"east_m_s\",\"north_m_s\",\"pressure_Pa\",\"density_kg_m3\",\"air_dust_kg_m2\",\"dust_tau\",\"green_ext_km_inv\",\"solar_cos\",\"air_heat_J_m2\"],\"bodies\":[";
    for (int body = 0; body < GlobeCount; ++body)
    {
        const auto& profile = SurveyAtmosphere::GetPlanet(body);
        FGlobe globe;
        globe.Initialize(body, rings);
        const int totalSteps = static_cast<int>(std::lround(profile.RotationHours * 240.));
        if (body) std::cout << ',';
        std::cout << "{\"id\":" << body << ",\"name\":\"" << profile.Name
            << "\",\"period_s\":" << profile.RotationHours*3600. << ",\"area_m2\":" << globe.AreaM2() << ",\"frames\":[";
        int step = 0;
        for (int frame = 0; frame <= 4; ++frame)
        {
            const int target = totalSteps * frame / 4;
            for (; step < target; ++step)
                globe.Step(15., SunAt(body, step*15.+7.5, epoch));
            const FVector sun = SunAt(body, step*15., epoch);
            const auto inventory = globe.Inventory();
            if (frame) std::cout << ',';
            std::cout << "{\"time_s\":" << step*15 << ",\"sun\":[" << sun.X << ',' << sun.Y << ',' << sun.Z
                << "],\"mineral_kg\":" << inventory.Dust << ",\"cells\":[\n";
            for (int i = 0; i < globe.CellCount(); ++i)
            {
                const auto& n = globe.Normal(i);
                const auto& c = globe.Column(i);
                const auto east = EastAt(n);
                const auto sample = globe.Read(n);
                const auto optics = SurveyAtmosphere::SampleOptics(profile, 0., sample.DustDepth);
                if (i) std::cout << ",\n";
                std::cout << '[' << c.GroundK << ',' << c.AirK() << ',' << c.Wind.Dot(east) << ','
                          << c.Wind.Dot(FVector::CrossProduct(n,east)) << ',' << sample.PressurePa << ','
                          << sample.DensityKgM3 << ',' << c.AirDust << ',' << sample.DustDepth << ','
                          << optics.GreenExtinctionPerKm() << ',' << n.Dot(sun) << ',' << c.AirHeat << ']';
            }
            std::cout << "]}";
        }
        std::cout << "]}";
    }
    std::cout << "]}\n";
}

