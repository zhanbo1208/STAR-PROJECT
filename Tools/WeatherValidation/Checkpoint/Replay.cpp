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
    UPlanetEnvironmentSubsystem World;
    FSurveyEnvironmentSave Saved, Actual;
    if (std::string_view(Argv[1]) == "write")
    {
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
    ++Bad.Schema;
    Bad.Checksum = Bad.ComputeChecksum();
    Reject(Bad);
    std::cout << "PASS: fresh-process replay of all 4 bodies/clock, 5 atomic rejection cases.\n";
}
