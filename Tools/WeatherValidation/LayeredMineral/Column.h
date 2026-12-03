#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

// Research operators for a fixed-mass-fraction column. State and rates are SI.
namespace LayeredMineral
{
struct Split
{
    double lower;
    double upper;
};

// Equal and opposite exchanges yield exponential decay of the contrast.
// A source into the lower layer changes both the column mean and its contrast.
struct Relaxation
{
    double decay;
    double sourceSeconds;

    static Relaxation Create(double rate, double dt)
    {
        if (!(rate >= 0. && dt >= 0.) || !std::isfinite(rate) || !std::isfinite(dt))
            throw std::invalid_argument("invalid relaxation rate or timestep");
        if (rate * dt == 0.) return {1., dt};
        return {std::exp(-rate * dt), -std::expm1(-rate * dt) / rate};
    }
};

inline double AdvanceContrast(double contrast, double rate, double source, double dt)
{
    const auto step = Relaxation::Create(rate, dt);
    return contrast * step.decay + source * step.sourceSeconds;
}

inline Split Reconstruct(double mean, double contrast, double lowerFraction)
{
    return {mean + (1. - lowerFraction) * contrast, mean - lowerFraction * contrast};
}

struct Layers
{
    // The host owns the mean thermodynamic state and tangent wind.
    double temperatureContrastK = 0.;
    double eastShearMS = 0.;
    double northShearMS = 0.;

    void Advance(double heatCapacity, double lowerFraction, double lowerHeatFluxWM2,
                 const Relaxation& step)
    {
        if (!(lowerFraction > 0. && lowerFraction < 1. && heatCapacity >= 0.))
            throw std::invalid_argument("invalid layer fraction or column heat capacity");
        if (heatCapacity == 0.)
        {
            if (lowerHeatFluxWM2 != 0.) throw std::invalid_argument("heat source without gas");
            return;
        }
        temperatureContrastK = temperatureContrastK * step.decay
            + lowerHeatFluxWM2 / (lowerFraction * heatCapacity) * step.sourceSeconds;
        eastShearMS *= step.decay;
        northShearMS *= step.decay;
    }

    void Advance(double heatCapacity, double lowerFraction, double lowerHeatFluxWM2,
                 double rate, double dt)
    {
        Advance(heatCapacity, lowerFraction, lowerHeatFluxWM2, Relaxation::Create(rate, dt));
    }
};

// Hydrostatic interfaces at the top, interlayer boundary and ground.
inline Split PressuresPa(double gasKgM2, double lowerFraction, double gravityMS2)
{
    const double datum = gasKgM2 * gravityMS2;
    return {datum, datum * (1. - lowerFraction)};
}

struct Bin
{
    double ground = 0., lower = 0., upper = 0.; // kg/m²
    double Total() const { return ground + lower + upper; }
};

struct Mineral
{
    std::array<Bin, 2> bins;
};

struct Particle
{
    double diameterM;
    double densityKgM3;
    double extinctionEfficiency;
    double ExtinctionM2Kg() const { return 1.5 * extinctionEfficiency / (densityKgM3 * diameterM); }
};

constexpr std::array<Particle, 2> Particles = {{{2.e-6, 2600., 2.}, {12.e-6, 2600., 2.}}};

struct Fall
{
    double speedMS;
    double knudsen;
    double reynolds;
    bool InTestEnvelope() const { return knudsen < 10. && reynolds < 0.1; }
};

// Constant viscosity is a declared research parameter. Validity diagnostics
// accompany each estimate so rarefied cases can be declined by the caller.
inline Fall Settling(const Particle& grain, double gravity, double gasDensity,
                     double pressurePa, double viscosity)
{
    if (!(gasDensity > 0. && gasDensity < grain.densityKgM3 && pressurePa > 0.
          && viscosity > 0. && gravity > 0.))
        throw std::invalid_argument("settling model requires a carrier gas");
    const double meanFreePath = viscosity * std::sqrt(1.5707963267948966 / (pressurePa * gasDensity));
    const double kn = 2. * meanFreePath / grain.diameterM;
    const double slip = 1. + kn * (1.257 + .4 * std::exp(-1.1 / kn));
    const double v = (grain.densityKgM3 - gasDensity) * gravity * grain.diameterM * grain.diameterM
                   * slip / (18. * viscosity);
    return {v, kn, gasDensity * v * grain.diameterM / viscosity};
}

inline double FractionMoved(double rate, double dt)
{
    return -std::expm1(-rate * dt);
}

// Convex combination of both original donor pools; avoids cancellation for
// complete mixing, stiff rates and very small tracer masses.
inline void Mix(Bin& b, double lowerFraction, double rate, double dt)
{
    const double f = FractionMoved(rate, dt);
    const double up = b.lower * ((1. - lowerFraction) * f);
    const double down = b.upper * (lowerFraction * f);
    b.lower = (b.lower - up) + down;
    b.upper = (b.upper - down) + up;
}

inline void Move(double& donor, double& receiver, double fraction)
{
    const double amount = donor * fraction;
    donor -= amount;
    receiver += amount;
}

struct Forcing
{
    double lowerFraction;
    double mixingRateS;
    double windMS;
    double gasDensityKgM3;
    double liftThresholdPa;
    double lowerDepthM;
    double upperDepthM;
    double captureFactor;
    double geologySourceKgM2S;
};

struct Flux
{
    double emitted, deposited, supplied; // kg/m² during this step
};

// Symmetric composition of exact unidirectional and mixing flows for frozen forcing.
// The geological input is supplied by the caller and is an open ledger term.
inline Flux AdvanceBin(Bin& b, const Forcing& f, double fallSpeedMS, double dt)
{
    if (!(dt >= 0. && f.lowerFraction > 0. && f.lowerFraction < 1. && f.mixingRateS >= 0.
          && f.windMS >= 0. && f.gasDensityKgM3 >= 0. && f.liftThresholdPa > 0.
          && f.lowerDepthM > 0. && f.upperDepthM > 0. && f.captureFactor >= 0.
          && f.geologySourceKgM2S >= 0. && fallSpeedMS >= 0.))
        throw std::invalid_argument("invalid mineral forcing");
    const double supplied = f.geologySourceKgM2S * dt;
    const double liftRate = std::max(0., .5 * f.gasDensityKgM3 * f.windMS * f.windMS
                                      / f.liftThresholdPa - 1.) / 3600.;
    const double lift = FractionMoved(liftRate, .5 * dt);
    const double settle = FractionMoved(fallSpeedMS / f.upperDepthM, .5 * dt);
    const double capture = FractionMoved(fallSpeedMS * f.captureFactor / f.lowerDepthM, dt);
    b.ground += .5 * supplied;
    double emitted = b.ground * lift;
    Move(b.ground, b.lower, lift);
    Mix(b, f.lowerFraction, f.mixingRateS, .5 * dt);
    Move(b.upper, b.lower, settle);
    const double deposited = b.lower * capture;
    Move(b.lower, b.ground, capture);
    Move(b.upper, b.lower, settle);
    Mix(b, f.lowerFraction, f.mixingRateS, .5 * dt);
    emitted += b.ground * lift;
    Move(b.ground, b.lower, lift);
    b.ground += .5 * supplied;
    return {emitted, deposited, supplied};
}
}

