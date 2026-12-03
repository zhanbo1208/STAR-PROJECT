// Only the world host and Unreal reflection/CRC services are substituted.
// The checkpoint capture, restore, validation, clock and solver compile from production.
#pragma once

#include "SurveyEnvironmentClock.h"
#include "SurveyWeather.h"
#include <cstdint>
#include <zlib.h>

#define USTRUCT(...)
#define UPROPERTY(...)
#define GENERATED_BODY()
using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
using int64 = std::int64_t;
enum class ESurveyBodyId : uint8 {Unknown, Meridian, Ferrum, Rime, Cinder, Star};

struct FCrc
{
    static uint32 MemCrc32(const void* Data, int32 Size, uint32 Seed = 0)
    {
        return crc32(Seed, static_cast<const Bytef*>(Data), Size);
    }
};

struct FSurveyEnvironmentSave;
class UPlanetEnvironmentSubsystem
{
public:
    SurveyEnvironment::FClock Clock;
    FVector MeridianDeckDriftKm{};
    FVector EpochSun, SceneEpochSun;
    bool bUseSavedEpochSun = false;
    SurveyWeather::FGlobe Globes[SurveyWeather::GlobeCount];
    explicit UPlanetEnvironmentSubsystem(FVector SceneSun) : EpochSun(SceneSun), SceneEpochSun(SceneSun)
    {
        for (int I = 0; I < SurveyWeather::GlobeCount; ++I) Globes[I].Initialize(I);
    }
    void Advance(double Seconds)
    {
        Clock.Advance(Seconds, [this](double Dt, double Midpoint)
        {
            for (int I = 0; I < SurveyWeather::GlobeCount; ++I)
                Globes[I].Step(Dt, SurveyWeather::SunAt(I, Midpoint, EpochSun));
        });
    }
    static ESurveyBodyId BodyAtProfile(int I) { return static_cast<ESurveyBodyId>(I + 1); }
    void Capture(FSurveyEnvironmentSave& Out) const;
    bool Restore(const FSurveyEnvironmentSave& In);
    void UpdateMeridianSky() {}
    void UpdateMeanAerosol() {}
};
