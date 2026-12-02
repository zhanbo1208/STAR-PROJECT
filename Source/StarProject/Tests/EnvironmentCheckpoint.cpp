#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "../PlanetEnvironmentSubsystem.h"
#include "../SurveyJournal.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"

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
    TestTrue(TEXT("Tagged serialization preserves the unit forcing bearing"),
        Loaded->Environment.EpochSun.Equals(Journal->Environment.EpochSun, 1.e-14));

    for (const int32 Schema : {1, 2})
    {
        auto* Prior = DuplicateObject<USurveyJournal>(Journal, GetTransientPackage());
        Prior->Environment.Schema = Schema;
        Prior->Environment.EpochSun = FVector::ZeroVector;
        if (Schema == 1) Prior->Environment.MeridianDeckDriftKm = FVector::ZeroVector;
        Prior->Environment.Checksum = Prior->Environment.ComputeChecksum();
        TArray<uint8> OldBytes;
        if (!TestTrue(TEXT("Encode prior environment schema"), UGameplayStatics::SaveGameToMemory(Prior, OldBytes))) return false;
        auto* Old = Cast<USurveyJournal>(UGameplayStatics::LoadGameFromMemory(OldBytes));
        TestTrue(TEXT("Prior snapshot validates with original checksum layout"),
            Old && Old->Valid() && Old->Environment.Schema == Schema);
    }

    // Test the production selection/migration path without using player slots.
    const FString Prefix = TEXT("SurveyWeatherQA_") + FGuid::NewGuid().ToString();
    const FString LegacySlot = Prefix + TEXT("0");
    const FString OlderSlot = USurveyJournal::EnvironmentSlot(Prefix, 1);
    const FString NewerSlot = USurveyJournal::EnvironmentSlot(Prefix, 0);
    ON_SCOPE_EXIT {
        for (const FString& Slot : {LegacySlot, OlderSlot, NewerSlot})
            UGameplayStatics::DeleteGameInSlot(Slot, 0);
    };
    auto* Legacy = NewObject<USurveyJournal>();
    Legacy->Version = 2;
    Legacy->Generation = 2;
    if (!TestTrue(TEXT("Write isolated v2 slot"), UGameplayStatics::SaveGameToSlot(Legacy, LegacySlot, 0))) return false;
    int64 Generation = 0;
    auto Read = [&](bool Previous) { return USurveyJournal::ReadCheckpoint(Prefix, Previous, Generation); };
    auto* Selected = Read(false);
    TestTrue(TEXT("Legacy slot participates in first migration"), Selected && Selected->Version == 2 && Generation == 2);

    Loaded->Generation = 3;
    if (!TestTrue(TEXT("Write first migrated snapshot"), UGameplayStatics::SaveGameToSlot(Loaded, OlderSlot, 0))) return false;
    Selected = Read(true);
    TestTrue(TEXT("First migrated generation can roll back to legacy"), Selected && Selected->Version == 2 && Generation == 3);

    Legacy->Generation = 100;
    if (!TestTrue(TEXT("Prepare newer old-format slot"), UGameplayStatics::SaveGameToSlot(Legacy, LegacySlot, 0))) return false;
    Selected = Read(false);
    TestTrue(TEXT("Independent old-format progress cannot displace active scoped profile"), Selected && Selected->Version == 3 && Generation == 3);

    Loaded->Generation = 4;
    Loaded->Environment.Bodies[1].Columns[7] += .001;
    if (!TestTrue(TEXT("Write corrupted newer generation"), UGameplayStatics::SaveGameToSlot(Loaded, NewerSlot, 0))) return false;
    Selected = Read(false);
    TestTrue(TEXT("Corrupt new generation falls back to intact scoped slot"), Selected && Selected->Valid() && Generation == 3);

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
