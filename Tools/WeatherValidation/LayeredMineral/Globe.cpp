#include "Column.h"
#include "SurveyWeather.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <bit>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace LayeredMineral;
using SurveyWeather::FGlobe;
using Clock = std::chrono::steady_clock;
static const FVector Star = FVector{1., .19, .08}.GetSafeNormal();
static constexpr double Dt = 15., Fraction = .3;

static void Check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

static std::ofstream Table(const std::string& path, const char* header)
{
    std::ofstream file(path);
    if (!file) throw std::runtime_error("cannot write " + path);
    file << std::setprecision(15) << header << '\n';
    return file;
}

static double Percentile(std::vector<double> data, double p)
{
    std::sort(data.begin(), data.end());
    return data[static_cast<size_t>(std::ceil(p*data.size()))-1];
}

static void AdvanceLayers(const FGlobe& g, std::vector<Layers>& layers)
{
    const auto propagator = Relaxation::Create(1./7200., Dt);
    for (int i = 0; i < g.CellCount(); ++i)
    {
        const auto& column = g.Column(i);
        const double sensible = 2.8 * (column.GroundK - column.AirK());
        layers[i].Advance(column.HeatCapacity(), Fraction, sensible, propagator);
    }
}

static void Benchmark(int body, int rings, std::ofstream& out)
{
    FGlobe baseline, candidate;
    baseline.Initialize(body, rings); candidate.Initialize(body, rings);
    std::vector<Layers> layers(candidate.CellCount());
    std::array<std::vector<double>, 2> times;
    double maxContrast = 0.;
    for (int t = 0; t < 900; ++t)
    {
        const auto sun = SurveyWeather::SunAt(body, (t+.5)*Dt, Star);
        for (int j = 0; j < 2; ++j)
        {
            const int which = (j+t)%2;
            auto start = Clock::now();
            if (which == 0) baseline.Step(Dt, sun);
            else
            {
                AdvanceLayers(candidate, layers);
                candidate.Step(Dt, sun);
            }
            if (t >= 100) times[which].push_back(
                std::chrono::duration<double, std::micro>(Clock::now()-start).count());
        }
        for (const auto& layer : layers) maxContrast = std::max(maxContrast, std::abs(layer.temperatureContrastK));
    }
    TArray<double> a, b;
    baseline.Pack(a); candidate.Pack(b);
    Check(a == b, "research sidecar altered host result");
    Check(maxContrast > 0. && std::isfinite(maxContrast), "missing thermal response");
    std::uint64_t digest = 14695981039346656037ULL;
    for (double value : a)
    {
        const auto bits = std::bit_cast<std::uint64_t>(value);
        for (int shift = 0; shift < 64; shift += 8)
        {
            digest ^= (bits >> shift) & 255U;
            digest *= 1099511628211ULL;
        }
    }
    const auto& planet = SurveyAtmosphere::GetPlanet(body);
    auto gas = candidate.Read(FVector::XAxisVector);
    const auto fine = Settling(Particles[0], gas.GravityMS2, gas.DensityKgM3, gas.PressurePa, 1.8e-5);
    const auto coarse = Settling(Particles[1], gas.GravityMS2, gas.DensityKgM3, gas.PressurePa, 1.8e-5);
    out << planet.Name << ',' << candidate.CellCount() << ',' << maxContrast << ','
        << Percentile(times[0], .5) << ',' << Percentile(times[0], .95) << ','
        << Percentile(times[1], .5) << ',' << Percentile(times[1], .95) << ','
        << a.Num()*sizeof(double) << ',' << layers.size()*sizeof(Layers) << ','
        << layers.size()*sizeof(Mineral) << ',' << fine.knudsen << ',' << coarse.knudsen << ','
        << (fine.InTestEnvelope() && coarse.InTestEnvelope()) << ',' << std::hex << digest << std::dec << '\n';
}

constexpr int Boxes = 4;
using Road = std::array<Mineral, Boxes>;

static void Advect(Road& road, double signedCourant)
{
    Check(std::abs(signedCourant) <= 1., "regional CFL");
    const Road before = road;
    const double f = std::abs(signedCourant);
    for (int i = 0; i < Boxes; ++i)
    {
        const int upstream = (i + (signedCourant >= 0. ? Boxes-1 : 1)) % Boxes;
        for (int b = 0; b < 2; ++b)
        {
            const Bin& here = before[i].bins[b];
            const Bin& there = before[upstream].bins[b];
            road[i].bins[b].lower = (1.-f)*here.lower + f*there.lower;
            road[i].bins[b].upper = (1.-f)*here.upper + f*there.upper;
        }
    }
}

static double Sum(const Road& road)
{
    double v = 0.;
    for (const auto& box : road) for (const auto& grain : box.bins) v += grain.Total();
    return v;
}

struct Scenario
{
    const char* name;
    double thresholdPa, trap, geology;
    bool gust;
};

static void Regional(const Scenario& s, std::ofstream& out, std::ofstream& summary)
{
    constexpr int body = 1; // Ferrum
    constexpr double cellLength = 2000., lowDepth = 60., highDepth = 140.;
    FGlobe globe;
    globe.Initialize(body);
    const int site = globe.ContainingCell(FVector::XAxisVector);
    const auto& reference = globe.Column(site);
    const double startingMass = reference.AirDust + reference.SurfaceDust;
    Road road{};
    for (auto& box : road)
        for (auto& bin : box.bins) bin.ground = .5*startingMass;
    const double initial = Sum(road);
    double supply = 0., emitted = 0., deposited = 0., maxResidual = 0., peakDownwind = 0.;
    std::array<double, 2> peakAir{}, finalAir{};
    Layers local{};
    for (int t = 0; t <= 12*3600; t += int(Dt))
    {
        const auto reading = globe.Read(globe.Normal(site));
        const auto& global = globe.Column(site);
        const double flow = .15 * reading.Wind.Dot(SurveyWeather::EastAt(globe.Normal(site)));
        if (t % 3600 == 0 || t == 900 || t == 1800)
        {
            for (int i = 0; i < Boxes; ++i)
            {
                const auto& fine = road[i].bins[0];
                const auto& coarse = road[i].bins[1];
                const double ext = (fine.lower*Particles[0].ExtinctionM2Kg()
                                  + coarse.lower*Particles[1].ExtinctionM2Kg())/lowDepth;
                out << s.name << ',' << t << ',' << i << ',' << global.GroundK << ',' << global.AirK()
                    << ',' << local.temperatureContrastK << ',' << flow << ','
                    << fine.lower << ',' << fine.upper << ',' << coarse.lower << ',' << coarse.upper
                    << ',' << ext << ',' << supply << ',' << deposited << ',' << emitted << '\n';
            }
        }
        if (t == 12*3600) break;
        const bool storm = s.gust && t < 1800;
        for (int i = 0; i < Boxes; ++i)
        {
            // A synthetic source at box zero; measured parent wind and gas provide background forcing.
            const double wind = std::abs(flow) + ((storm && i == 0) ? 28. : 0.);
            for (int bin = 0; bin < 2; ++bin)
            {
                const auto fall = Settling(Particles[bin], reading.GravityMS2, reading.DensityKgM3,
                                           reading.PressurePa, 1.8e-5);
                Check(fall.InTestEnvelope(), "Ferrum grain outside drag envelope");
                Forcing forcing{Fraction, 1./1200., wind, reading.DensityKgM3, s.thresholdPa,
                    lowDepth, highDepth, i == 1 ? s.trap : 1.,
                    (i == 0 && t < 3600) ? s.geology*.5 : 0.};
                const auto flux = AdvanceBin(road[i].bins[bin], forcing, fall.speedMS, Dt);
                emitted += flux.emitted; deposited += flux.deposited; supply += flux.supplied;
            }
        }
        Advect(road, (flow + (storm ? 10. : 0.))*Dt/cellLength);
        peakDownwind = std::max(peakDownwind, road[1].bins[0].lower+road[1].bins[1].lower);
        for (int b = 0; b < 2; ++b)
        {
            finalAir[b] = 0.;
            for (const auto& box : road)
            {
                const Bin& grain = box.bins[b];
                Check(grain.lower >= 0. && grain.upper >= 0. && grain.ground >= 0., "negative road inventory");
                finalAir[b] += grain.lower + grain.upper;
            }
            peakAir[b] = std::max(peakAir[b], finalAir[b]);
        }
        maxResidual = std::max(maxResidual, std::abs(Sum(road)-initial-supply)/initial);
        local.Advance(global.HeatCapacity(), Fraction, 2.8*(global.GroundK-global.AirK()), 1./7200., Dt);
        globe.Step(Dt, SurveyWeather::SunAt(body, t+.5*Dt, Star));
    }
    Check(maxResidual < 1e-9, "regional inventory failed");
    if (s.gust)
    {
        Check(peakDownwind > 0., "gust failed to reach downwind location");
        Check(finalAir[1]/peakAir[1] < finalAir[0]/peakAir[0], "size sorted decay");
    }
    summary << s.name << ',' << initial << ',' << supply << ',' << emitted << ',' << deposited
            << ',' << peakDownwind << ',' << peakAir[0] << ',' << finalAir[0] << ',' << peakAir[1]
            << ',' << finalAir[1] << ',' << maxResidual << '\n';
}

// One-way, closed slab at one actual cell, each planet's own rotation duration.
static void Background(int body, std::ofstream& out)
{
    FGlobe globe;
    globe.Initialize(body);
    const int site = globe.ContainingCell(FVector::XAxisVector);
    const auto& start = globe.Column(site);
    const double airStart = start.AirDust;
    Mineral mineral{};
    for (auto& bin : mineral.bins)
        bin = {.5*start.SurfaceDust, .5*Fraction*airStart, .5*(1.-Fraction)*airStart};
    const double inventory = start.SurfaceDust + airStart;
    double supplied = 0., deposited = 0., peakPressure = 0., initialToFinal = 0.;
    bool validatedDrag = true;
    const auto& planet = SurveyAtmosphere::GetPlanet(body);
    const int duration = static_cast<int>(3600.*planet.RotationHours);
    for (int t = 0; t < duration; t += int(Dt))
    {
        const auto at = globe.Read(globe.Normal(site));
        const double wind = at.Wind.Size();
        peakPressure = std::max(peakPressure, .5*at.DensityKgM3*wind*wind);
        std::array<Fall,2> falls{};
        for (int b = 0; b < 2; ++b)
        {
            falls[b] = Settling(Particles[b], at.GravityMS2, at.DensityKgM3, at.PressurePa, 1.8e-5);
            validatedDrag = validatedDrag && falls[b].InTestEnvelope();
        }
        if (validatedDrag)
        {
            for (int b = 0; b < 2; ++b)
            {
                const Forcing forcing{Fraction, 1./1200., wind, at.DensityKgM3, 8., 60., 140., 1., 0.};
                const auto flux = AdvanceBin(mineral.bins[b], forcing, falls[b].speedMS, Dt);
                supplied += flux.emitted; deposited += flux.deposited;
            }
            const double total = mineral.bins[0].Total()+mineral.bins[1].Total();
            initialToFinal = std::max(initialToFinal, std::abs(total-inventory)/inventory);
        }
        globe.Step(Dt, SurveyWeather::SunAt(body,t+.5*Dt,Star));
    }
    Check(initialToFinal < 1e-9, "background cycle mineral ledger");
    out << planet.Name << ',' << duration << ',' << peakPressure << ',' << airStart << ','
        << globe.Column(site).AirDust << ',' << validatedDrag;
    if (validatedDrag)
        out << ',' << supplied << ',' << deposited << ',' << mineral.bins[0].lower+mineral.bins[0].upper
            << ',' << mineral.bins[1].lower+mineral.bins[1].upper << ',' << initialToFinal;
    else out << ",,,,,";
    out << '\n';
}


int main(int argc, char** argv)
{
    if (argc != 2) throw std::runtime_error("pass output directory");
    const std::string output = argv[1];
    auto bench = Table(output+"/global.csv", "planet,cells,max_layer_contrast_K,baseline_p50_us,baseline_p95_us,layered_p50_us,layered_p95_us,baseline_packed_bytes,extra_layer_payload_bytes,extra_mineral_payload_bytes,fine_Kn,coarse_Kn,both_in_drag_envelope,packed_fnv1a64");
    for (int body = 0; body < 4; ++body)
        for (int rings : {6, 12, 24}) Benchmark(body, rings, bench);
    auto background = Table(output+"/background.csv", "planet,duration_s,max_dynamic_pressure_Pa,parent_air_start_kg_m2,parent_air_end_kg_m2,drag_supported,shadow_emitted_kg_m2,shadow_deposited_kg_m2,shadow_fine_end_kg_m2,shadow_coarse_end_kg_m2,shadow_max_relative_residual");
    for (int body = 0; body < 4; ++body) Background(body, background);
    auto series = Table(output+"/regional.csv", "scenario,s,box,parent_ground_K,parent_air_K,layer_contrast_K,background_east_m_s,fine_lower_kg_m2,fine_upper_kg_m2,coarse_lower_kg_m2,coarse_upper_kg_m2,local_extinction_m_inv,supply_sum_kg_m2,deposition_sum_kg_m2,emission_sum_kg_m2");
    auto summary = Table(output+"/regional_summary.csv", "scenario,initial_sum_kg_m2,supply_sum_kg_m2,emission_sum_kg_m2,deposition_sum_kg_m2,downwind_peak_lower_kg_m2,fine_peak_sum_kg_m2,fine_final_sum_kg_m2,coarse_peak_sum_kg_m2,coarse_final_sum_kg_m2,max_relative_inventory_residual");
    for (const Scenario& scenario : {Scenario{"calm", 8., 1., 0., false},
         Scenario{"gust", 8., 1., 0., true}, Scenario{"trap", 8., 2., 0., true},
         Scenario{"threshold", 16., 1., 0., true}, Scenario{"open", 8., 1., 1e-7, true}})
        Regional(scenario, series, summary);
}


