// Four real independent production globes. This program owns all threads and
// never calls a UObject. Timed regions exclude CSV output and reference checks.
#include "SurveyEnvironmentClock.h"
#include "SurveyOpticalPath.h"
#include "Adapter.h"
#include "SurveyEnvironmentSave.h"
#include <array>
#include <barrier>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace
{
using namespace SurveyWeather;
using Clock = std::chrono::steady_clock;
using FWorlds = std::array<FGlobe, GlobeCount>;
using FPacked = std::array<TArray<double>, GlobeCount>;
constexpr int Warm = 3, Samples = 31;
const FVector Epoch = FVector(1., .19, .08).GetSafeNormal();
struct FStats { double P50, P95; };
void Check(bool Passed, const char* Description)
{
    if (!Passed) throw std::runtime_error(Description);
}

template<class F>
FStats Time(int Batch, F&& Operation)
{
    std::array<double, Samples> Values;
    for (int Sample = -Warm; Sample < Samples; ++Sample)
    {
        auto Begin = Clock::now();
        for (int I = 0; I < Batch; ++I) Operation(I);
        const double Us = std::chrono::duration<double, std::micro>(Clock::now() - Begin).count() / Batch;
        if (Sample >= 0) Values[Sample] = Us;
    }
    std::sort(Values.begin(), Values.end());
    return {Values[Samples / 2], Values[std::size_t(std::ceil(.95 * Samples)) - 1]};
}
void Init(FWorlds& Worlds, int Rings)
{
    for (int B = 0; B < GlobeCount; ++B) Worlds[B].Initialize(B, Rings);
}
void Tick(FWorlds& Worlds, double Mid)
{
    for (int B = 0; B < GlobeCount; ++B) Worlds[B].Step(15., SunAt(B, Mid, Epoch));
}
void Pack(const FWorlds& Worlds, FPacked& Packed)
{
    for (int B = 0; B < GlobeCount; ++B)
    {
        Packed[B].Reset(Worlds[B].CellCount() * FGlobe::ValuesPerColumn);
        Worlds[B].Pack(Packed[B]);
    }
}
void Run(int Rings)
{
    const auto BaseBytes = WeatherArrayBytes;
    FWorlds Serial;
    Init(Serial, Rings);
    const std::size_t Live = sizeof(Serial) + WeatherArrayBytes - BaseBytes;
    const int Cells = Serial[0].CellCount();
    const std::size_t PackedBytes = std::size_t(GlobeCount) * Cells * FGlobe::ValuesPerColumn * sizeof(double);
    const auto Row = [&](const char* Name, int Batch, FStats Stats)
    {
        std::cout << Rings << ',' << Cells << ',' << Name << ',' << Samples << ',' << Batch << ','
            << Stats.P50 << ',' << Stats.P95 << ',' << Live << ',' << PackedBytes << '\n';
    };
    double Guard = 0.;
    Row("init_and_destroy_4", 1, Time(1, [&](int)
    {
        FWorlds Fresh;
        Init(Fresh, Rings);
        Guard += Fresh[1].Column(1).GroundK;
    }));
    double SerialMid = 7.5;
    Row("step_4_serial", 1, Time(1, [&](int) { Tick(Serial, SerialMid); SerialMid += 15.; }));

    // Persistent fixed-index worker trial, including wake/synchronization.
    // The arrays have fixed sizes after Initialize; their allocation counter is
    // used only by single-threaded setup/teardown in this default-kernel run.
    FWorlds Parallel;
    Init(Parallel, Rings);
    std::barrier Start(GlobeCount + 1), Finish(GlobeCount + 1);
    double ParallelMid = 7.5;
    {
        std::array<std::jthread, GlobeCount> Workers;
        for (int B = 0; B < GlobeCount; ++B)
            Workers[B] = std::jthread([&, B]
            {
                for (int I = 0; I < Warm + Samples; ++I)
                {
                    Start.arrive_and_wait();
                    Parallel[B].Step(15., SunAt(B, ParallelMid, Epoch));
                    Finish.arrive_and_wait();
                }
            });
        Row("step_4_fixed_workers", 1, Time(1, [&](int)
        {
            Start.arrive_and_wait();
            Finish.arrive_and_wait();
            ParallelMid += 15.;
        }));
    }
    FPacked Snapshot, Other;
    Pack(Serial, Snapshot);
    Pack(Parallel, Other);
    Check(SerialMid == ParallelMid && Snapshot == Other, "threaded checkpoint diverged");
    const auto Capacity = WeatherArrayBytes;
    Row("pack_reused_4", 16, Time(16, [&](int I)
    {
        Pack(Serial, Snapshot);
        Guard += Snapshot[I % GlobeCount][5];
    }));
    Check(WeatherArrayBytes == Capacity, "retained snapshot unexpectedly resized");
    Row("pack_fresh_4", 16, Time(16, [&](int I)
    {
        FPacked Fresh;
        Pack(Serial, Fresh);
        Guard += Fresh[I % GlobeCount][5];
    }));
    Row("validate_columns_4", 8, Time(8, [&](int)
    {
        for (const auto& Data : Snapshot) Check(FGlobe::ValidData(Data, Rings), "invalid generated checkpoint");
    }));
    Row("unpack_validated_4", 16, Time(16, [&](int I)
    {
        for (int B = 0; B < GlobeCount; ++B) Parallel[B].Unpack(Snapshot[B]);
        Guard += Parallel[I % GlobeCount].Column(1).GroundK;
    }));
    std::array<FVector, 128> Directions;
    for (int I = 0; I < int(Directions.size()); ++I)
    {
        const double Z = -1. + (I + .5) * 2. / Directions.size(), Lon = I * 2.399963229728653;
        const double H = std::sqrt(1. - Z * Z);
        Directions[I] = FVector(H * std::cos(Lon), H * std::sin(Lon), Z);
    }
    Row("point_at_2km_1", int(Directions.size()), Time(int(Directions.size()), [&](int I)
    {
        const auto R = Serial[I % GlobeCount].ReadAtAltitude(Directions[I], 2000.);
        Guard += R.PressurePa + R.Wind.X;
    }));
    Row("optical_path32_1", 16, Time(16, [&](int I)
    {
        const int B = I % GlobeCount;
        const auto& Planet = SurveyAtmosphere::GetPlanet(B);
        const auto U = Directions[I], V = EastAt(U);
        const auto A = U * (Planet.RadiusKm + 2.);
        const auto Ray = SurveyAtmosphere::SampleWeatherGreenPathKm(Planet, Serial[B], 1., A, A + V * 12., 32);
        Check(Ray.Samples == 64 && Ray.Status == SurveyAtmosphere::EGreenPathStatus::Integrated, "optical sample count");
        Guard += Ray.Transmission;
    }));
    if (Rings == FGlobe::Rings)
    {
        UPlanetEnvironmentSubsystem World(Epoch);
        for (int B = 0; B < GlobeCount; ++B) World.Globes[B].Unpack(Snapshot[B]);
        FSurveyEnvironmentSave Saved;
        World.Capture(Saved);
        Row("schema3_capture_crc_4", 4, Time(4, [&](int) { World.Capture(Saved); Guard += Saved.Checksum; }));
        Row("schema3_validate_crc_4", 4, Time(4, [&](int) { Check(Saved.Valid(), "schema validation"); }));
        Row("schema3_restore_4", 4, Time(4, [&](int) { Check(World.Restore(Saved), "restore failure"); }));
        for (int B = 0; B < GlobeCount; ++B)
            Check(Saved.Bodies[B].Columns == Snapshot[B], "schema3 column round-trip");
    }
    SurveyEnvironment::FClock SimClock;
    Check(SimClock.Restore(Warm + Samples, 0., 1.), "clock start");
    Row("backlog_8x4_serial", 1, Time(1, [&](int)
    {
        const int Steps = SimClock.Advance(180., [&](double Dt, double Mid)
        { Check(Dt == 15., "nonuniform step"); Tick(Serial, Mid); });
        Check(Steps == 8, "unexpected catch-up cap");
    }));
    Check(SimClock.PendingSeconds() == (Warm + Samples) * 60., "unexpected pending debt");
    Check(std::isfinite(Guard) && Guard > 0., "optimizer guard");
}
}

int main()
{
    std::cout << "rings,cells_per_body,operation,samples,batch,p50_us,p95_us,globe_bytes_4,packed_bytes_4\n";
    std::cout << std::setprecision(10);
    for (int Rings : {6, 12, 24})
    {
        Run(Rings);
        Check(WeatherArrayBytes == 0, "host allocation imbalance");
    }
}
