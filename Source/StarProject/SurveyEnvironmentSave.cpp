#include "SurveyEnvironmentSave.h"
#include "PlanetEnvironmentSubsystem.h"
#include "SurveyCoordinates.h"
#include "SurveyWeather.h"
#include "Misc/Crc.h"

namespace
{
    constexpr int32 EnvironmentSchema = 3;
    static_assert(SurveyWeather::FGlobe::Count == 290 && SurveyWeather::FGlobe::ValuesPerColumn == 12,
        "A different weather packing layout needs a new checkpoint schema");
}

uint32 FSurveyEnvironmentSave::ComputeChecksum() const
{
    // Hash values separately so compiler padding never becomes part of the format.
    // The supported Windows x64 target and the numerical test host are little endian.
    uint32 Crc = FCrc::MemCrc32(&Schema, sizeof(Schema));
    Crc = FCrc::MemCrc32(&CompletedSteps, sizeof(CompletedSteps), Crc);
    Crc = FCrc::MemCrc32(&PendingSeconds, sizeof(PendingSeconds), Crc);
    Crc = FCrc::MemCrc32(&Rate, sizeof(Rate), Crc);
    if (Schema >= 2)
    {
        Crc = FCrc::MemCrc32(&MeridianDeckDriftKm.X, sizeof(double), Crc);
        Crc = FCrc::MemCrc32(&MeridianDeckDriftKm.Y, sizeof(double), Crc);
        Crc = FCrc::MemCrc32(&MeridianDeckDriftKm.Z, sizeof(double), Crc);
    }
    if (Schema >= 3)
    {
        Crc = FCrc::MemCrc32(&EpochSun.X, sizeof(double), Crc);
        Crc = FCrc::MemCrc32(&EpochSun.Y, sizeof(double), Crc);
        Crc = FCrc::MemCrc32(&EpochSun.Z, sizeof(double), Crc);
    }
    for (const auto& Body : Bodies)
    {
        Crc = FCrc::MemCrc32(&Body.BodyId, sizeof(Body.BodyId), Crc);
        Crc = FCrc::MemCrc32(Body.Columns.GetData(), Body.Columns.Num() * sizeof(double), Crc);
    }
    return Crc;
}

bool FSurveyEnvironmentSave::Valid() const
{
    const double DriftSquared = MeridianDeckDriftKm.SizeSquared();
    if (Schema < 1 || Schema > EnvironmentSchema || !FMath::IsFinite(DriftSquared) || DriftSquared > 1.e24 ||
        (Schema == 1 && DriftSquared != 0.) || Bodies.Num() != SurveyWeather::GlobeCount ||
        !SurveyEnvironment::FClock::IsValidState(CompletedSteps, PendingSeconds, Rate)) return false;
    const double SunSquared = EpochSun.SizeSquared();
    if (!FMath::IsFinite(SunSquared) ||
        (Schema >= 3 ? FMath::Abs(SunSquared - 1.) > 1.e-12 : SunSquared != 0.)) return false;
    for (int32 Index = 0; Index < Bodies.Num(); ++Index)
    {
        if (Bodies[Index].BodyId != static_cast<uint8>(UPlanetEnvironmentSubsystem::BodyAtProfile(Index)) ||
            !SurveyWeather::FGlobe::ValidData(Bodies[Index].Columns)) return false;
    }
    return ComputeChecksum() == Checksum;
}

void UPlanetEnvironmentSubsystem::Capture(FSurveyEnvironmentSave& Out) const
{
    Out.Schema = EnvironmentSchema;
    Out.CompletedSteps = Clock.CompletedSteps();
    Out.PendingSeconds = Clock.PendingSeconds();
    Out.Rate = Clock.Rate();
    Out.MeridianDeckDriftKm = MeridianDeckDriftKm;
    Out.EpochSun = EpochSun;
    Out.Bodies.SetNum(SurveyWeather::GlobeCount);
    for (int32 Index = 0; Index < Out.Bodies.Num(); ++Index)
    {
        auto& Body = Out.Bodies[Index];
        Body.BodyId = static_cast<uint8>(UPlanetEnvironmentSubsystem::BodyAtProfile(Index));
        Body.Columns.Reset(SurveyWeather::FGlobe::Count * SurveyWeather::FGlobe::ValuesPerColumn);
        Globes[Index].Pack(Body.Columns);
    }
    Out.Checksum = Out.ComputeChecksum();
}

bool UPlanetEnvironmentSubsystem::Restore(const FSurveyEnvironmentSave& In)
{
    // Validate every body before touching a live world, even for caller-supplied snapshots.
    if (!In.Valid() || !Clock.Restore(In.CompletedSteps, In.PendingSeconds, In.Rate)) return false;
    for (int32 Index = 0; Index < In.Bodies.Num(); ++Index)
        Globes[Index].Unpack(In.Bodies[Index].Columns);
    MeridianDeckDriftKm = In.MeridianDeckDriftKm;
    bUseSavedEpochSun = In.Schema >= 3;
    EpochSun = bUseSavedEpochSun ? In.EpochSun : SceneEpochSun;
    UpdateMeanAerosol();
    UpdateMeridianSky();
    return true;
}
