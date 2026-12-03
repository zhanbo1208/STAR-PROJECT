#pragma once

#include "CoreMinimal.h"
#include "SurveyEnvironmentSave.generated.h"

USTRUCT()
struct FSurveyEnvironmentBodySave
{
    GENERATED_BODY()
    UPROPERTY() uint8 BodyId = 0;
    UPROPERTY() TArray<double> Columns;
};

USTRUCT()
struct FSurveyEnvironmentSave
{
    GENERATED_BODY()
    // Schema 1 fixes body order, the solver parameters, 12x24 rings/sectors,
    // deterministic profile initialization and 12 double-precision fields per cell.
    UPROPERTY() int32 Schema = 0;
    UPROPERTY() int64 CompletedSteps = 0;
    UPROPERTY() double PendingSeconds = 0.;
    UPROPERTY() double Rate = 1.;
    // Schema 2 persists the authoritative wind integral used by the cloud deck.
    UPROPERTY() FVector MeridianDeckDriftKm = FVector::ZeroVector;
    // Schema 3 records the fixed stellar forcing direction at simulation time zero.
    UPROPERTY() FVector EpochSun = FVector::ZeroVector;
    UPROPERTY() TArray<FSurveyEnvironmentBodySave> Bodies;
    UPROPERTY() uint32 Checksum = 0;
    bool Valid() const;
    uint32 ComputeChecksum() const;
};
