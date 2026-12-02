// Exercise the same four-globe stepping sequence as the UE subsystem on the CPU.
#include "SurveyEnvironmentClock.h"
#include "SurveyWeather.h"

#include <array>
#include <iostream>
#include <stdexcept>

namespace
{
using FClock = SurveyEnvironment::FClock;
constexpr int Planets = SurveyAtmosphere::PlanetCount;
using FPayload = std::array<TArray<double>, Planets>;

struct FRun
{
    FClock Clock;
    std::array<SurveyWeather::FGlobe, Planets> Globes;
    const FVector InitialSun = FVector(1.,.19,.08).GetSafeNormal();

    FRun()
    {
        for (int I=0; I<Planets; ++I) Globes[I].Initialize(I);
        Clock.SetRate(120.);
    }

    void Advance(double RealSeconds)
    {
        Clock.Advance(RealSeconds, [this](double Dt,double Middle) {
            for (int I=0; I<Planets; ++I)
                Globes[I].Step(Dt,SurveyWeather::SunAt(I,Middle,InitialSun));
        });
    }

    FPayload Pack() const
    {
        FPayload Out;
        for (int I=0; I<Planets; ++I) Globes[I].Pack(Out[I]);
        return Out;
    }

    void Resume(const FRun& Original)
    {
        if (!Clock.Restore(Original.Clock.CompletedSteps(),Original.Clock.PendingSeconds(),Original.Clock.Rate()))
            throw std::runtime_error("saved clock rejected");
        const FPayload Data=Original.Pack();
        for (int I=0; I<Planets; ++I)
        {
            if (!SurveyWeather::FGlobe::ValidData(Data[I])) throw std::runtime_error("saved weather rejected");
            Globes[I].Unpack(Data[I]);
        }
    }
};
}
int main()
{
    constexpr int SimulatedMinutes=60;
    constexpr int RealSeconds=SimulatedMinutes*60/120;
    FRun Reference;
    for (int Frame=0; Frame<RealSeconds*30; ++Frame) Reference.Advance(1./30.);

    FRun Interrupted;
    Interrupted.Advance(15.); // 120 integration steps accrue; this call performs only eight.
    if (Interrupted.Clock.PendingSeconds()<=FClock::StepSeconds) throw std::runtime_error("no backlog");
    FRun Resumed;
    Resumed.Resume(Interrupted);
    Resumed.Clock.SetRate(0.);
    Resumed.Advance(5.); // Paused wall time advances neither the sun nor a solver.
    Resumed.Clock.SetRate(120.);
    for (int Frame=0; Frame<(RealSeconds-15)*144; ++Frame) Resumed.Advance(1./144.);
    const auto Gold=Reference.Pack();
    if (Reference.Clock.CompletedSteps()!=240 || Resumed.Clock.CompletedSteps()!=240 || Gold!=Resumed.Pack())
        throw std::runtime_error("frame schedule or restart changed one or more weather columns");
    for (int Body=0; Body<Planets; ++Body)
    {
        const auto& P=SurveyAtmosphere::GetPlanet(Body);
        const auto Sun=SurveyWeather::SunAt(Body,P.RotationHours*900., FVector::XAxisVector);
        const auto Solar=SurveyEnvironment::SolarAngles(1.,0.,0.,Sun.X,Sun.Y,Sun.Z);
        if (!Solar.Valid || std::abs(Solar.LocalHours-18.)>1.e-10 || std::abs(Solar.AzimuthDegrees-270.)>1.e-10)
            throw std::runtime_error("solver and local solar time disagree on prograde rotation");
    }
    std::cout<<"PASS: four independent packed weather states identical after 1 h at 120x, 30 vs 144 FPS, "
        "15 s hitch, pending-debt restart and pause/resume; all four profiles agree on sunset.\n";
}
