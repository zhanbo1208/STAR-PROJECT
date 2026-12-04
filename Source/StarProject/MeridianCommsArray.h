#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurveyOrbitSystem.h"
#include "MeridianCommsArray.generated.h"

class UStaticMeshComponent;

UCLASS()
class AMeridianCommsArray : public AActor
{
    GENERATED_BODY()
public:
    AMeridianCommsArray();
    static constexpr const TCHAR* AtlasId = TEXT("body-1a23027f-bcd9-490d-ad92-bdae77d2c1f5");
    static constexpr const TCHAR* BeaconSource = TEXT("Quantum/MeridianCommsArray01");
    static constexpr const TCHAR* BeaconLabel = TEXT("Q3 / Meridian Comms Array 01");
    static void Deploy(UWorld* World,const ASurveyOrbitSystem& System);
    const FAtlasOrbit& Elements() const { return Orbit; }
    virtual void Tick(float DeltaSeconds) override;
    FTransform FrameAt(double Seconds) const;
    double OrbitSeconds() const { return Elapsed; }
    double PeriodSeconds() const { return 2.*UE_DOUBLE_PI/Orbit.Rate; }
    void SetOrbitSeconds(double Seconds);

private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Antenna;
    FAtlasOrbit Orbit;
    double Elapsed=0.;
};
