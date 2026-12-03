#include "SurveyAtmosphereModel.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace
{
constexpr double Pi = 3.14159265358979323846;
constexpr double UniversalGasConstant = 8.314462618;
constexpr double SecondsPerDay = 86400.;

struct FSlipLaw
{
    double Alpha;
    double Beta;
    double Gamma;
};

constexpr FSlipLaw Davies{1.257, .4, 1.1};
constexpr FSlipLaw AllenRaabe{1.14, .521, .895};

void Require(bool Value, const char* Message)
{
    if (!Value) throw std::runtime_error(Message);
}

double MolarMass(const SurveyAtmosphere::FGasMix& Gas)
{
    return .0280134 * Gas.Nitrogen + .0319988 * Gas.Oxygen
        + .0440095 * Gas.CarbonDioxide + .039948 * Gas.Argon;
}

double MeanFreePath(double Viscosity, double Pressure, double GasConstant, double Temperature)
{
    return Viscosity / Pressure * std::sqrt(Pi * GasConstant * Temperature / 2.);
}

double SlipCorrection(double Diameter, double MeanPath, const FSlipLaw& Law)
{
    const double Knudsen = 2. * MeanPath / Diameter;
    return 1. + Knudsen * (Law.Alpha + Law.Beta * std::exp(-Law.Gamma / Knudsen));
}

double SettlingVelocity(double Diameter, double ParticleDensity, double GasDensity,
    double Gravity, double Viscosity, double MeanPath, const FSlipLaw& Law)
{
    return std::max(0., ParticleDensity - GasDensity) * Gravity * Diameter * Diameter
        * SlipCorrection(Diameter, MeanPath, Law) / (18. * Viscosity);
}

double ResidenceSeconds(double Diameter, double ParticleDensity,
    const SurveyAtmosphere::FSample& Surface, double DustHeight, double Viscosity,
    double MeanPath, const FSlipLaw& Law)
{
    return DustHeight / SettlingVelocity(Diameter, ParticleDensity, Surface.DensityKgM3,
        Surface.GravityMS2, Viscosity, MeanPath, Law);
}

double DiameterForResidence(double TargetSeconds, double ParticleDensity,
    const SurveyAtmosphere::FSample& Surface, double DustHeight, double Viscosity,
    double MeanPath, const FSlipLaw& Law)
{
    double Lower = 1.e-10;
    double Upper = 1.e-3;
    Require(ResidenceSeconds(Lower, ParticleDensity, Surface, DustHeight, Viscosity, MeanPath, Law)
        > TargetSeconds, "lower particle bound settles too quickly");
    Require(ResidenceSeconds(Upper, ParticleDensity, Surface, DustHeight, Viscosity, MeanPath, Law)
        < TargetSeconds, "upper particle bound settles too slowly");
    for (int Iteration = 0; Iteration < 100; ++Iteration)
    {
        const double Middle = std::sqrt(Lower * Upper);
        if (ResidenceSeconds(Middle, ParticleDensity, Surface, DustHeight, Viscosity, MeanPath, Law)
            > TargetSeconds)
            Lower = Middle;
        else
            Upper = Middle;
    }
    return std::sqrt(Lower * Upper);
}
}

int main()
{
    try
    {
        std::cout << "body,authored_optical_depth,target_residence_days,particle_density_kg_m3,viscosity_Pa_s,"
            "surface_pressure_Pa,surface_temperature_K,gas_density_kg_m3,gravity_m_s2,"
            "dust_height_m,mean_free_path_m,davies_diameter_um,allen_raabe_diameter_um,"
            "relative_slip_model_spread,davies_knudsen_number,davies_slip_correction,"
            "settling_velocity_m_s,particle_reynolds,relative_residence_error\n";
        constexpr double TargetDays[] = {2., 365., 3650.};
        constexpr double ParticleDensities[] = {1000., 2500., 5000.};
        // Broad bracket for the unknown mixture viscosity. This is a sensitivity
        // input, not a gas-property claim or a production parameter.
        constexpr double Viscosities[] = {1.e-5, 2.e-5};
        const double MeanLatitude = std::asin(1. / std::sqrt(3.));
        double MaximumReynolds = 0.;
        double MaximumRelativeError = 0.;
        double MaximumModelSpread = 0.;

        for (int Body = 0; Body < SurveyAtmosphere::PlanetCount; ++Body)
        {
            const auto& Planet = SurveyAtmosphere::GetPlanet(Body);
            const auto Surface = SurveyAtmosphere::Sample(Planet, 0., MeanLatitude);
            const double DustHeight = 1000. * SurveyAtmosphere::SampleOptics(
                Planet, 0., Planet.DustOpticalDepth).DustHeightKm;
            const double GasConstant = UniversalGasConstant / MolarMass(Planet.Gas);
            Require(Surface.PressurePa > 0. && Surface.TemperatureK > 0.
                && Surface.DensityKgM3 > 0. && DustHeight > 0., "invalid surface column");

            for (double Viscosity : Viscosities)
            {
                const double MeanPath = MeanFreePath(Viscosity, Surface.PressurePa,
                    GasConstant, Surface.TemperatureK);
                Require(MeanPath > 0. && std::isfinite(MeanPath), "invalid mean free path");
                for (double ParticleDensity : ParticleDensities)
                    for (double Days : TargetDays)
                    {
                        const double Target = Days * SecondsPerDay;
                        const double Diameter = DiameterForResidence(Target, ParticleDensity,
                            Surface, DustHeight, Viscosity, MeanPath, Davies);
                        const double AllenDiameter = DiameterForResidence(Target, ParticleDensity,
                            Surface, DustHeight, Viscosity, MeanPath, AllenRaabe);
                        const double ModelSpread = std::abs(AllenDiameter - Diameter) / Diameter;
                        const double Knudsen = 2. * MeanPath / Diameter;
                        const double Slip = SlipCorrection(Diameter, MeanPath, Davies);
                        const double Velocity = SettlingVelocity(Diameter, ParticleDensity,
                            Surface.DensityKgM3, Surface.GravityMS2, Viscosity, MeanPath, Davies);
                        const double Reynolds = Surface.DensityKgM3 * Velocity * Diameter / Viscosity;
                        const double Error = std::abs(DustHeight / Velocity - Target) / Target;
                        MaximumReynolds = std::max(MaximumReynolds, Reynolds);
                        MaximumRelativeError = std::max(MaximumRelativeError, Error);
                        MaximumModelSpread = std::max(MaximumModelSpread, ModelSpread);
                        std::cout << std::setprecision(12) << Planet.Name << ','
                            << Planet.DustOpticalDepth << ',' << Days << ','
                            << ParticleDensity << ',' << Viscosity << ',' << Surface.PressurePa << ','
                            << Surface.TemperatureK << ',' << Surface.DensityKgM3 << ','
                            << Surface.GravityMS2 << ',' << DustHeight << ',' << MeanPath << ','
                            << Diameter * 1.e6 << ',' << AllenDiameter * 1.e6 << ',' << ModelSpread << ','
                            << Knudsen << ',' << Slip << ',' << Velocity << ',' << Reynolds << ','
                            << Error << '\n';
                    }
            }
        }
        Require(MaximumReynolds < .1, "Stokes regime exceeded");
        Require(MaximumRelativeError < 1.e-12, "residence inversion inaccurate");
        Require(MaximumModelSpread < .05, "slip-law sensitivity exceeds five percent");
        return 0;
    }
    catch (const std::exception& Error)
    {
        std::cerr << "Particle residence experiment failed: " << Error.what() << '\n';
        return 1;
    }
}
