#include "Column.h"
#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>

using namespace LayeredMineral;

static void Check(bool value, const char* name)
{
    if (!value) throw std::runtime_error(name);
}

static void Metric(const char* name, double value, const char* unit)
{
    std::cout << name << ',' << std::setprecision(16) << value << ',' << unit << '\n';
}

using Vector = std::array<double, 3>;

static Vector Add(const Vector& a, const Vector& b, double scale)
{
    return {a[0] + scale*b[0], a[1] + scale*b[1], a[2] + scale*b[2]};
}

template<typename Derivative>
static Vector RK4(Vector x, double duration, int n, Derivative rates)
{
    const double dt = duration / n;
    for (int i = 0; i < n; ++i)
    {
        const auto a = rates(x), b = rates(Add(x, a, .5*dt));
        const auto c = rates(Add(x, b, .5*dt)), d = rates(Add(x, c, dt));
        for (int j = 0; j < 3; ++j) x[j] += (a[j] + 2.*b[j] + 2.*c[j] + d[j]) * dt / 6.;
    }
    return x;
}

static void VerifyThermal()
{
    double error = 0., closure = 0., singleError = 0.;
    constexpr double f = .3, duration = 187., rate = .006;
    for (double capacity : {1e-9, 3e5, 1e9})
    for (double contrast : {-38., 0., 56.})
    for (double meanHeating : {-0.02, 0., .04})
    {
        const Split old = Reconstruct(300., contrast, f);
        const double conductance = rate * f * (1.-f) * capacity;
        const double flux = meanHeating * capacity;
        auto reference = RK4({old.lower, old.upper, 0.}, duration, 2000, [&](const Vector& t) -> Vector {
            const double exchange = conductance * (t[0]-t[1]);
            return {(flux-exchange)/(f*capacity), exchange/((1.-f)*capacity), 0.};
        });
        Layers layer{contrast, 7., -13.};
        layer.Advance(capacity, f, flux, rate, duration);
        const double mean = 300. + meanHeating*duration;
        const Split actual = Reconstruct(mean, layer.temperatureContrastK, f);
        error = std::max({error, std::abs(actual.lower-reference[0]), std::abs(actual.upper-reference[1])});
        singleError = std::max({singleError, std::abs(mean-reference[0]), std::abs(mean-reference[1])});
        closure = std::max(closure, std::abs(f*actual.lower+(1.-f)*actual.upper-mean)/mean);
        Check(std::abs(layer.eastShearMS-7.*std::exp(-rate*duration)) < 1e-13, "east momentum");
        Check(std::abs(layer.northShearMS+13.*std::exp(-rate*duration)) < 1e-13, "north momentum");
    }
    Check(error < 1e-8 && closure < 1e-14, "two-reservoir verification");
    Check(AdvanceContrast(7., 0., .5, 100.) == 57., "zero exchange");
    Check(AdvanceContrast(-8., 10., 0., 10000.) == 0., "stiff exchange");
    Layers vacuum{};
    vacuum.Advance(0., f, 0., rate, 300.);
    bool rejected = false;
    try { vacuum.Advance(0., f, 1., rate, 300.); } catch (const std::invalid_argument&) { rejected = true; }
    Check(rejected && vacuum.temperatureContrastK == 0., "vacuum branch");
    double pressureResidual = 0.;
    for (double m : {1e-12, 50., 28000.})
    {
        const double g = 5.7, gasR = 271., temperature = 254.;
        auto pressures = PressuresPa(m, f, g);
        const double z = -gasR*temperature/g*std::log(1.-f);
        const double lowerTop = pressures.lower * std::exp(-g*z/(gasR*temperature));
        const double predictedGround = pressures.upper + f*m*g;
        pressureResidual = std::max({pressureResidual, std::abs(lowerTop/pressures.upper-1.),
            std::abs(predictedGround/pressures.lower-1.)});
    }
    Check(pressureResidual < 1e-14, "hydrostatic interface");
    Metric("two_layer_rk4_max_error", error, "K");
    Metric("single_layer_rk4_max_error", singleError, "K");
    Metric("weighted_mean_max_relative_error", closure, "1");
    Metric("pressure_interface_max_relative_error", pressureResidual, "1");
}

static void VerifyMineral()
{
    double tracerError = 0.;
    for (double rate : {0., 1e-7, .015, 100.})
    for (double total : {1e-18, .007, 10.})
    {
        const double f = .35, lower = .85*total;
        Bin bin{0., lower, total-lower};
        const double expected = f*total + (lower-f*total)*std::exp(-300.*rate);
        Mix(bin, f, rate, 300.);
        tracerError = std::max(tracerError, std::abs(bin.lower-expected)/total);
        Check(bin.lower >= 0. && bin.upper >= 0., "tracer sign");
        Check(std::abs(bin.Total()/total-1.) < 1e-14, "tracer mass");
    }
    Check(tracerError < 1e-14, "tracer relaxation");
    Metric("tracer_mix_max_relative_error", tracerError, "1");
    constexpr double duration = 3600., fall = .04;
    Forcing f{.3, .0012, 30., .2, 25., 60., 140., 1.4, 2e-7};
    const double lift = (.5*f.gasDensityKgM3*f.windMS*f.windMS/f.liftThresholdPa-1.)/3600.;
    const auto reference = RK4({.2,.03,.01}, duration, 24000, [&](const Vector& x) -> Vector {
        const double up = f.mixingRateS*((1.-f.lowerFraction)*x[1]-f.lowerFraction*x[2]);
        const double emit = x[0]*lift, drop = x[1]*fall*f.captureFactor/f.lowerDepthM;
        const double down = x[2]*fall/f.upperDepthM;
        return {f.geologySourceKgM2S+drop-emit, emit-drop+down-up, up-down};
    });
    double previous = 0., worstClosure = 0.;
    for (int dt : {60, 30, 15, 5})
    {
        Bin bin{.2,.03,.01};
        double sources = 0., emitted = 0., deposited = 0.;
        for (int t = 0; t < int(duration); t += dt)
        {
            const auto flux = AdvanceBin(bin, f, fall, dt);
            emitted += flux.emitted; deposited += flux.deposited; sources += flux.supplied;
            Check(bin.ground >= 0. && bin.lower >= 0. && bin.upper >= 0., "mineral sign");
        }
        const double error = std::max({std::abs(bin.ground-reference[0]),
            std::abs(bin.lower-reference[1]), std::abs(bin.upper-reference[2])});
        Check(dt == 60 || previous/error > 3.7, "operator splitting convergence");
        previous = error;
        const std::string id = "mineral_rk4_linf_dt" + std::to_string(dt);
        Metric(id.c_str(), error, "kg/m2");
        worstClosure = std::max({worstClosure, std::abs(bin.Total()-.24-sources)/.24,
            std::abs(bin.ground-.2-sources-deposited+emitted)/.24});
    }
    Check(worstClosure < 1e-12, "open ledger closure");
    Metric("open_mineral_max_relative_ledger_error", worstClosure, "1");
    const auto fine = Settling(Particles[0], 8., .3, 25000., 1.8e-5);
    const auto coarse = Settling(Particles[1], 8., .3, 25000., 1.8e-5);
    const auto rare = Settling(Particles[0], 8., 1e-8, .001, 1.8e-5);
    Check(fine.InTestEnvelope() && coarse.InTestEnvelope() && !rare.InTestEnvelope(), "drag validity");
    Check(coarse.speedMS > fine.speedMS, "settling ordering");
    const double ratio = Particles[0].ExtinctionM2Kg()/Particles[1].ExtinctionM2Kg();
    Check(std::abs(ratio - 6.) < 1e-13, "size specific optics");
    Metric("coarse_to_fine_settling_speed", coarse.speedMS/fine.speedMS, "1");
    Metric("fine_to_coarse_equal_mass_optical_depth", ratio, "1");
}

int main()
{
    std::cout << "metric,value,unit\n";
    VerifyThermal();
    VerifyMineral();
}

