#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "../PlanetEnvironmentSubsystem.h"
#include "../SurveyJournal.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnvironmentCheckpointCompatibility,
    "StarProject.Journal.EnvironmentCompatibility",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEnvironmentCheckpointCompatibility::RunTest(const FString&)
{
    UWorld* World = GEngine->GameViewport->GetWorld();
    auto* Environment = World->GetSubsystem<UPlanetEnvironmentSubsystem>();
    if (!TestNotNull(TEXT("Game world has an environment"), Environment)) return false;

    // Serialize the real tagged save class. Legacy version checks ignore the
    // absent environment field (schema 0 is the default constructed on UE load).
    auto* Journal = NewObject<USurveyJournal>();
    Journal->Generation = 1;
    for (const int32 Version : {1, 2})
    {
        Journal->Version = Version;
        TArray<uint8> Bytes;
        if (!TestTrue(TEXT("Encode legacy-compatible checkpoint"), UGameplayStatics::SaveGameToMemory(Journal, Bytes))) return false;
        auto* Loaded = Cast<USurveyJournal>(UGameplayStatics::LoadGameFromMemory(Bytes));
        TestTrue(TEXT("Missing weather accepted at legacy revisions"),
            Loaded && Loaded->Version == Version && Loaded->Environment.Schema == 0 && Loaded->Valid());
    }

    Journal->Version = USurveyJournal::EnvironmentVersion;
    TestFalse(TEXT("New save requires a complete snapshot"), Journal->Valid());
    Environment->Capture(Journal->Environment);
    if (!TestTrue(TEXT("Complete environment is valid"), Journal->Valid())) return false;
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Encode all four bodies"), UGameplayStatics::SaveGameToMemory(Journal, Bytes))) return false;
    auto* Loaded = Cast<USurveyJournal>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestTrue(TEXT("Decode and validate all four bodies"), Loaded && Loaded->Valid())) return false;

    for (int32 I = 0; I < SurveyWeather::GlobeCount; ++I)
        TestTrue(TEXT("Tagged save round-trips each packed double"), Loaded->Environment.Bodies[I].Columns == Journal->Environment.Bodies[I].Columns);
    TestEqual(TEXT("Clock, fields and identity survive serialization"), Loaded->Environment.Checksum, Journal->Environment.Checksum);

    auto Damaged = Journal->Environment;
    Damaged.Bodies.Last().Columns.Pop();
    TestFalse(TEXT("Short inactive world's columns rejected"), Environment->Restore(Damaged));

    Damaged = Journal->Environment;
    Damaged.Bodies[0].Columns[7] += .001;
    TestFalse(TEXT("In-range corrupted data rejected by its checksum"), Environment->Restore(Damaged));

    Damaged = Journal->Environment;
    Damaged.Rate = -1.;
    Damaged.Checksum = Damaged.ComputeChecksum();
    TestFalse(TEXT("Invalid clock rejected"), Environment->Restore(Damaged));

    Damaged = Journal->Environment;
    Damaged.Bodies[1].BodyId = Damaged.Bodies[0].BodyId;
    Damaged.Checksum = Damaged.ComputeChecksum();
    TestFalse(TEXT("Duplicate body identity rejected"), Environment->Restore(Damaged));

    Damaged = Journal->Environment;
    ++Damaged.Schema;
    Damaged.Checksum = Damaged.ComputeChecksum();
    TestFalse(TEXT("Unsupported weather model rejected"), Environment->Restore(Damaged));

    FSurveyEnvironmentSave After;
    Environment->Capture(After);
    TestEqual(TEXT("Rejected restores leave live world untouched"), After.Checksum, Journal->Environment.Checksum);
    return true;
}
#endif
