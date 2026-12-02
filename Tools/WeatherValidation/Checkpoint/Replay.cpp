#include "Adapter.h"
#include "SurveyEnvironmentSave.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
// A fixed-length, same-build test fixture moves the fields between processes.
// UE tagged serialization and actual slots are covered by the in-game tests.
template<class Stream, class T>
void Transfer(Stream& File, T& Value)
{
    if constexpr (std::is_same_v<Stream, std::ofstream>)
        File.write(reinterpret_cast<const char*>(&Value), sizeof(Value));
    else
        File.read(reinterpret_cast<char*>(&Value), sizeof(Value));
}
template<class Stream>
void TransferSnapshot(Stream& File, FSurveyEnvironmentSave& S)
{
    Transfer(File, S.Schema);
    Transfer(File, S.CompletedSteps);
    Transfer(File, S.PendingSeconds);
    Transfer(File, S.Rate);
    Transfer(File, S.MeridianDeckDriftKm.X);
    Transfer(File, S.MeridianDeckDriftKm.Y);
    Transfer(File, S.MeridianDeckDriftKm.Z);
    Transfer(File, S.EpochSun.X);
    Transfer(File, S.EpochSun.Y);
    Transfer(File, S.EpochSun.Z);
    S.Bodies.SetNum(SurveyWeather::GlobeCount);
    for (auto& Body : S.Bodies)
    {
        Transfer(File, Body.BodyId);
        Body.Columns.SetNum(SurveyWeather::FGlobe::Count * SurveyWeather::FGlobe::ValuesPerColumn);
        for (auto& Value : Body.Columns) Transfer(File, Value);
    }
    Transfer(File, S.Checksum);
    if (!File) throw std::runtime_error("Fixture I/O failed");
}
void Advance(UPlanetEnvironmentSubsystem& World)
{
    for (int I = 0; I < 123; ++I) World.Advance(.5);
}
void Check(bool Result, const char* Message)
{
    if (!Result) throw std::runtime_error(Message);
}
}

int main(int Argc, char** Argv)
{
    if (Argc != 3) return 2;
    const bool Writing = std::string_view(Argv[1]) == "write";
    // A changed authored star bearing must not alter the continued weather.
    UPlanetEnvironmentSubsystem World(Writing ? FVector{.6, .8, 0.} : FVector::ZAxisVector);
    FSurveyEnvironmentSave Saved, Actual;
    if (Writing)
    {
        World.MeridianDeckDriftKm = {.6, -1.75, .85};
        Advance(World);
        World.Capture(Saved);
        std::ofstream Out(Argv[2], std::ios::binary);
        TransferSnapshot(Out, Saved);
        Advance(World);
        World.Capture(Actual);
        TransferSnapshot(Out, Actual);
        return 0;
    }
    std::ifstream In(Argv[2], std::ios::binary);
    TransferSnapshot(In, Saved);
    FSurveyEnvironmentSave Expected;
    TransferSnapshot(In, Expected);
    Check(World.Restore(Saved), "Valid state rejected");
    Check((World.EpochSun - FVector{.6, .8, 0.}).SizeSquared() == 0., "Saved forcing epoch lost");
    Advance(World);
    World.Capture(Actual);
    Check(Actual.Checksum == Expected.Checksum, "Restart clock/field mismatch");
    for (int I = 0; I < SurveyWeather::GlobeCount; ++I)
        Check(Actual.Bodies[I].Columns == Expected.Bodies[I].Columns, "Restart field mismatch");

    auto Reject = [&](const FSurveyEnvironmentSave& Invalid)
    {
        Check(!World.Restore(Invalid), "Invalid snapshot accepted");
        FSurveyEnvironmentSave After;
        World.Capture(After);
        Check(After.Checksum == Actual.Checksum, "Failed restore mutated state");
    };
    auto Bad = Saved;
    Bad.Bodies[2].Columns[7] += .001;
    Reject(Bad);
    Bad = Saved;
    Bad.Bodies[3].Columns.pop_back();
    Reject(Bad);
    Bad = Saved;
    Bad.Bodies[1].BodyId = Bad.Bodies[0].BodyId;
    Bad.Checksum = Bad.ComputeChecksum();
    Reject(Bad);
    Bad = Saved;
    Bad.CompletedSteps = -1;
    Bad.Checksum = Bad.ComputeChecksum();
    Reject(Bad);
    Bad = Saved;
    Bad.MeridianDeckDriftKm.X = 1.e14;
    Bad.Checksum = Bad.ComputeChecksum();
    Reject(Bad);
    Bad = Saved;
    ++Bad.Schema;
    Bad.Checksum = Bad.ComputeChecksum();
    Reject(Bad);
    Bad = Saved;
    Bad.EpochSun = FVector::ZeroVector;
    Bad.Checksum = Bad.ComputeChecksum();
    Reject(Bad);
    Bad = Saved;
    Bad.EpochSun = FVector::ZAxisVector;
    Reject(Bad);
    for (const int Schema : {1, 2})
    {
        auto Prior = Saved;
        Prior.Schema = Schema;
        Prior.EpochSun = {};
        if (Schema == 1) Prior.MeridianDeckDriftKm = {};
        Prior.Checksum = Prior.ComputeChecksum();
        Check(World.Restore(Prior), "Previous weather schema rejected");
        World.Capture(Actual);
        Check(Actual.Schema == 3 && (Actual.EpochSun - World.SceneEpochSun).SizeSquared() == 0.
            && (Actual.MeridianDeckDriftKm - Prior.MeridianDeckDriftKm).SizeSquared() == 0.,
            "Legacy weather migration did not recover map bearing and cloud displacement");
    }
    std::cout << "PASS: fresh-process replay of 4 bodies with a changed map sun, clock/drift, "
                 "schema 1/2 migration, 8 atomic rejection cases.\n";
}
