#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraTypes.h"

class ASurveyOrbitalStation;
class SSurveyTitle;

// The second shot covers the return of the camera and the reset of port traffic.
struct FSurveyTitleScene
{
    static constexpr double Shot = 18.;
    static constexpr double Dissolve = 1.5;
    double Seconds = 0.;
    double Blend() const;
    FMinimalViewInfo View;
    TWeakObjectPtr<ASurveyOrbitalStation> Station;
    struct FShuttle
    {
        TWeakObjectPtr<AActor> Hull;
        TArray<TObjectPtr<class UProceduralMeshComponent>> Skids, Braces;
        void Spawn(UWorld& World);
    };
    FShuttle Inbound, Outbound;
    TSharedPtr<SSurveyTitle> Menu;
    void Advance(float Delta);
    void Update();
#if WITH_DEV_AUTOMATION_TESTS
    bool bHold = false;
#endif
};
