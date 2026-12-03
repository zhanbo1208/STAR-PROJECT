#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurveyRover.generated.h"

class UStaticMeshComponent;

UCLASS()
class ASurveyRover : public AActor
{
    GENERATED_BODY()

public:
    ASurveyRover();

    bool ParkNear(const FVector& GroundSpot, const FVector& Heading, const AActor& Pilot);
    bool CanBoard(const FVector& Eye, const AActor& Pilot) const;
    bool FindExit(const AActor& Pilot, double PreferredSide, FVector& Eye) const;
    void Drive(double Throttle, double Steering, bool bBrake, float Dt, const AActor& Pilot);
    double SpeedCmPerSecond() const { return Speed; }
    FVector DriverEye() const;

private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
    double Speed = 0.;
    bool SupportPose(const FVector& Around, const FVector& Heading, const AActor& Pilot,
        FVector& Location, FQuat& Rotation) const;
    bool Blocked(const FVector& Start, const FVector& End, const FQuat& Rotation,
        const AActor& Pilot) const;
};
