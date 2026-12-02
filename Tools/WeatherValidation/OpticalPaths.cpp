// Straight-ray optical depth from production atmosphere profiles and moving mineral dust.
#include "SurveyOpticalPath.h"
#include "SurveyWeather.h"
#include <array>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string_view>

using namespace SurveyAtmosphere;

static void Require(bool Pass, const char* What)
{
    if (!Pass) { std::cerr << "Optical path check failed: " << What << '\n'; std::exit(1); }
}

static void GeometryCases()
{
    constexpr double Radius = 20., Height = 5., Beta = .012;
    constexpr int Panels = 3;
    const auto Check = [](FVector A, FVector B, int N = 3)
    {
        return IntegrateGreenPathKm(A, B, Radius, Height, N, [](FVector) { return Beta; });
    };
    const auto Tangent = Check({20., -1.e7, 0.}, {20., 1.e7, 0.});
    // 15-20-25 triangle. A 30 km chord touches the datum at its midpoint.
    Require(Tangent.Status == EGreenPathStatus::Integrated && Tangent.Samples == 2 * Panels
        && std::abs(Tangent.InAtmosphereKm - 30.) < 1.e-12
        && std::abs(Tangent.GreenOpticalDepth - 30. * Beta) < 1.e-13, "distant tangent, clipped shell");
    const auto Radial = Check({0., 20., 0.}, {0., 1.e7, 0.});
    Require(std::abs(Radial.InAtmosphereKm - 5.) < 1.e-12, "one-sided radial shell clipping");
    const auto Oblique = Check({-80., 62.5, 0.}, {80., -57.5, 0.});
    Require(Oblique.Status == EGreenPathStatus::BelowDatum && Oblique.Samples == 0, "oblique interior chord");
    const FVector Normal = FVector(1., 2., -3.).GetSafeNormal();
    const FVector Axis = FVector::CrossProduct(Normal, FVector::ZAxisVector).GetSafeNormal();
    const auto FarTangent = Check(Radius * Normal - 1.e7 * Axis, Radius * Normal + 1.e7 * Axis);
    Require(FarTangent.Status == EGreenPathStatus::Integrated
        && std::abs(FarTangent.InAtmosphereKm - 30.) < 1.e-7, "non-axis-aligned distant tangency");
    Require(Check({1., 0., 0.}, {1., 0., 0.}).Status == EGreenPathStatus::BelowDatum, "interior point");
    for (const auto& Path : {Check({25., -1.e4, 0.}, {25., 1.e4, 0.}),
            Check({35., 0., 0.}, {31., 0., 0.}), Check({21., 0., 0.}, {21., 0., 0.})})
        Require(Path.Status == EGreenPathStatus::Integrated && Path.Samples == 0 && Path.Transmission == 1.,
            "empty optical interval");
    Require(Check({21., 0., 0.}, {22., 0., 0.}, 513).Status == EGreenPathStatus::InvalidInput
        && Check({21., 0., 0.}, {22., 0., 0.}, 0).Status == EGreenPathStatus::InvalidInput,
        "quadrature budget");
    const double NaN = std::numeric_limits<double>::quiet_NaN();
    Require(Check({NaN, 0., 0.}, {20., 1., 0.}).Status == EGreenPathStatus::InvalidInput, "invalid endpoint");
    for (const double Bad : {-1., NaN, std::numeric_limits<double>::infinity()})
    {
        const auto Failed = IntegrateGreenPathKm({20.,0.,0.}, {22.,0.,0.}, Radius, Height, 1,
            [Bad](FVector) { return Bad; });
        Require(Failed.Status == EGreenPathStatus::InvalidExtinction && Failed.Samples == 1, "invalid opacity");
    }
    // Variable extinction along a ray whose cubic integrand has a known exact integral.
    const auto Cubic = IntegrateGreenPathKm({20.,0.,0.}, {24.,0.,0.}, Radius, Height, 1,
        [](FVector P) { return 1.e-3 * (1. + std::pow(P.X - 20., 3)); });
    Require(std::abs(Cubic.GreenOpticalDepth - .068) < 1.e-15, "single-panel cubic exactness");
}

static void Print(const FPlanet& Planet, const char* Case, int Panels, const FGreenPathResult& Ray,
    double Reference, double FixedColumn)
{
    Require(Ray.Status == EGreenPathStatus::Integrated && Ray.Samples == 2 * Panels, "complete integral");
    Require(std::abs(Ray.Transmission - std::exp(-Ray.GreenOpticalDepth)) < 1.e-14, "transmission");
    std::cout << Planet.Name << ',' << Case << ',' << Panels << ',' << Ray.Samples << ','
        << Ray.InAtmosphereKm << ',' << Ray.GreenOpticalDepth << ',' << Reference << ','
        << std::abs(Ray.GreenOpticalDepth - Reference) << ',' << Ray.Transmission << ',' << FixedColumn << '\n';
}

static void ProfileCases(int Body)
{
    const auto& Planet = GetPlanet(Body);
    const double Radius = Planet.RadiusKm;
    SurveyWeather::FGlobe Globe;
    Globe.Initialize(Body);
    // Controlled longitudinal plume on the normal 290-cell grid. Change loading only
    // for this fixture; the environment then evolves the perturbed column for one hour.
    TArray<double> Fields;
    Globe.Pack(Fields);
    const FVector PlumeAxis = FVector(1., .09, .11).GetSafeNormal();
    for (int I = 0; I < Globe.CellCount(); ++I)
        Fields[I * Globe.ValuesPerColumn + 7] *= 1. + 3. * std::exp((Globe.Normal(I).Dot(PlumeAxis) - 1.) / .016);
    Require(Globe.ValidData(Fields), "plume fixture");
    Globe.Unpack(Fields);
    for (int Step = 0; Step < 240; ++Step)
        Globe.Step(15., SurveyWeather::SunAt(Body, 15. * Step + 7.5, FVector::XAxisVector));

    const double DatumDust = Globe.Read(FVector::XAxisVector).DustDepth;
    const auto Base = SampleOptics(Planet, 0., DatumDust);
    const double Height = Base.TopKm();
    const auto DynamicBeta = [&](FVector PositionKm)
    {
        const double R = PositionKm.Size();
        return SampleOptics(Planet, (R - Radius) * 1000., Globe.Read(PositionKm / R).DustDepth).GreenExtinctionPerKm();
    };
    const double VerticalExact = Base.Green * Base.GasHeightKm * -std::expm1(-Height / Base.GasHeightKm)
        + (Base.GreenExtinctionPerKm() - Base.Green) * Base.DustHeightKm * -std::expm1(-Height / Base.DustHeightKm);
    double PreviousError = 0.;
    for (int Panels : {8, 16, 32, 64, 128, 256})
    {
        const auto Ray = SampleWeatherGreenPathKm(Planet, Globe, 1.,
            {Radius, 0., 0.}, {Radius + 100. * Height, 0., 0.}, Panels);
        const double Error = std::abs(Ray.GreenOpticalDepth - VerticalExact);
        if (Panels >= 32) Require(Error < PreviousError / 10., "vertical exponential fourth-order refinement");
        if (Panels == 256) Require(Error < 2.e-6 * VerticalExact, "vertical optical depth accuracy");
        PreviousError = Error;
        Print(Planet, "radial", Panels, Ray, VerticalExact, VerticalExact);
    }

    // Equatorial limb crosses the longitude wrap. Both endpoints are in vacuum.
    // Independent composite-midpoint reference with an analytic segment in y.
    const double Impact = Radius + 1.;
    const double YMax = std::sqrt((Radius + Height) * (Radius + Height) - Impact * Impact);
    const FVector A{Impact, -2. * YMax, 0.}, B{Impact, 2. * YMax, 0.};
    constexpr int Slices = 65536;
    const double Dy = 2. * YMax / Slices;
    double Reference = 0., FixedColumn = 0.;
    for (int I = 0; I < Slices; ++I)
    {
        const double Y = (I + .5) * Dy - YMax;
        const FVector P{Impact, Y, 0.};
        Reference += Dy * DynamicBeta(P);
        FixedColumn += Dy * SampleOptics(Planet, (P.Size() - Radius) * 1000., DatumDust).GreenExtinctionPerKm();
    }
    Require(std::abs(FixedColumn - Reference) > 1.e-3 * Reference, "ray samples varying dust columns");
    for (int Panels : {8, 16, 32, 64, 128, 256})
    {
        const auto Ray = SampleWeatherGreenPathKm(Planet, Globe, 1., A, B, Panels);
        const auto Reverse = SampleWeatherGreenPathKm(Planet, Globe, 1., B, A, Panels);
        Require(std::abs(Ray.GreenOpticalDepth - Reverse.GreenOpticalDepth) < 1.e-12 * Reference, "reciprocity");
        if (Panels == 128) Require(std::abs(Ray.GreenOpticalDepth - Reference) < 2.e-5 * Reference,
            "limb optical depth versus independent fine integration");
        const FVector Middle = .5 * (A + B);
        const auto First = SampleWeatherGreenPathKm(Planet, Globe, 1., A, Middle, Panels / 2);
        const auto Last = SampleWeatherGreenPathKm(Planet, Globe, 1., Middle, B, Panels / 2);
        Require(std::abs(First.Transmission * Last.Transmission - Ray.Transmission) < 1.e-13, "split-ray composition");
        Print(Planet, "limb", Panels, Ray, Reference, FixedColumn);
    }
    const auto Clear = SampleWeatherGreenPathKm(Planet, Globe, 0., A, B, 64);
    const auto Normal = SampleWeatherGreenPathKm(Planet, Globe, 1., A, B, 64);
    const auto Doubled = SampleWeatherGreenPathKm(Planet, Globe, 2., A, B, 64);
    Require(Clear.GreenOpticalDepth > 0. && Normal.GreenOpticalDepth > Clear.GreenOpticalDepth
        && std::abs(Doubled.GreenOpticalDepth + Clear.GreenOpticalDepth - 2. * Normal.GreenOpticalDepth)
            < 1.e-12 * Normal.GreenOpticalDepth, "scaled mineral opacity and preserved molecular opacity");
    Require(SampleWeatherGreenPathKm(Planet, Globe, -1., A, B, 64).Status == EGreenPathStatus::InvalidInput,
        "invalid authored scale");
}

static void BenchmarkLimb()
{
    const auto& Planet = GetPlanet(0);
    SurveyWeather::FGlobe Globe;
    Globe.Initialize(0);
    constexpr int RaysPerBatch = 256, Batches = 9;
    std::array<FVector, RaysPerBatch> Starts, Ends;
    for (int I = 0; I < RaysPerBatch; ++I)
    {
        const double Angle = 2. * UE_DOUBLE_PI * I / RaysPerBatch;
        const FVector Up{std::cos(Angle), std::sin(Angle), 0.}, East{-Up.Y, Up.X, 0.};
        Starts[I] = (Planet.RadiusKm + 1.) * Up - 1000. * East;
        Ends[I] = (Planet.RadiusKm + 1.) * Up + 1000. * East;
    }
    std::cout << "planet,ray,panels,nodes,batches,rays_per_batch,cpu_us_min,cpu_us_median,cpu_us_max,"
                 "wall_us_median,depth_checksum\n" << std::setprecision(12);
    for (int Panels : {8, 32, 64, 128, 256})
    {
        std::array<double, Batches> Cpu, Wall;
        double Checksum = 0.;
        for (int Batch = -1; Batch < Batches; ++Batch)
        {
            const auto StartWall = std::chrono::steady_clock::now();
            const auto StartCpu = std::clock();
            for (int I = 0; I < RaysPerBatch; ++I)
            {
                const auto Ray = SampleWeatherGreenPathKm(Planet, Globe, 1., Starts[I], Ends[I], Panels);
                Require(Ray.Samples == 2 * Panels, "benchmark sample count");
                Checksum += Ray.GreenOpticalDepth;
            }
            const auto ElapsedCpu = std::clock() - StartCpu;
            const auto ElapsedWall = std::chrono::steady_clock::now() - StartWall;
            if (Batch >= 0)
            {
                Cpu[Batch] = 1.e6 * ElapsedCpu / (CLOCKS_PER_SEC * double(RaysPerBatch));
                Wall[Batch] = std::chrono::duration<double, std::micro>(ElapsedWall).count() / RaysPerBatch;
            }
        }
        std::sort(Cpu.begin(), Cpu.end());
        std::sort(Wall.begin(), Wall.end());
        std::cout << Planet.Name << ",limb," << Panels << ',' << Panels * 2 << ',' << Batches << ','
            << RaysPerBatch << ',' << Cpu.front() << ',' << Cpu[Batches / 2] << ',' << Cpu.back() << ','
            << Wall[Batches / 2] << ',' << Checksum << '\n';
    }
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--benchmark") { BenchmarkLimb(); return 0; }
    if (argc != 1) { std::cerr << "Usage: OpticalPaths [--benchmark]\n"; return 2; }
    GeometryCases();
    std::cout << "body,ray,panels,samples,atmosphere_km,tau,reference_tau,absolute_tau_error,transmission,fixed_column_tau\n"
              << std::setprecision(13);
    for (int Body = 0; Body < PlanetCount; ++Body) ProfileCases(Body);
}
