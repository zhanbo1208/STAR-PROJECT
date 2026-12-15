#include "SurveyMode.h"
#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void ASurveyPawn::ReadFlightView(APlayerController& PC,float& Dx,float& Dy)
{
    if(PC.WasInputKeyJustPressed(EKeys::F4))
        bExternalView=!bExternalView;
    if(PC.WasInputKeyJustPressed(EKeys::Z))
    {
        bFreeLook=!bFreeLook;
        LookYaw=LookPitch=0.;
        // Do not carry the last mouse command or its automatic bank through
        // the handover. Preserve throttle, velocity and manual Q/E roll.
        TurnRatesRadS.Y=TurnRatesRadS.Z=0.;
        MouseBank=0.;
        MouseCue=FVector2D::ZeroVector;
        Dx=Dy=0.f;
    }
    if(!bFreeLook)return;
    // PC deltas already include the project's 0.07 mouse-axis sensitivity.
    LookYaw=FMath::UnwindDegrees(LookYaw+1.2*Dx);
    LookPitch=FMath::Clamp(LookPitch+Dy,-85.,85.);
    Dx=Dy=0.f;
}

void ASurveyPawn::UpdateFlightView()
{
    const FRotator Head(LookPitch,LookYaw,0.);
    if(!bExternalView)
    {
        Camera->SetRelativeLocationAndRotation(Cabin().Seat,Head);
        return;
    }

    // Orbit in hull space. Using the ship's up vector also works inverted
    // and on planets whose local vertical is unrelated to the world Z axis.
    const FTransform Hull=Ship->GetActorTransform();
    const FVector Pivot(0.,0.,105.);
    const FVector Start=Hull.TransformPosition(Pivot);
    const double Length=IsSurveyLaunch()?3050.:2640.;
    const double PitchDeg=FMath::Clamp(LookPitch-16.,-86.,85.);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipCamera),false,this);
    Query.AddIgnoredActor(Ship);
    FVector Best=Pivot;
    double Clearance=0.;
    // If the requested orbit dives into a deck, lift it until the hull fits.
    // Always check the entire arm including its end, even during a fast turn.
    for(double Elevation:{PitchDeg,-22.,-44.,-67.,-85.})
    {
        if(Elevation!=PitchDeg && Elevation>PitchDeg)continue;
        const FVector Arm=-FRotator(Elevation,LookYaw,0.).Vector()*Length;
        const FVector End=Hull.TransformPosition(Pivot+Arm);
        double Free=Length;
        for(ECollisionChannel Channel:{ECC_GameTraceChannel1,ECC_GameTraceChannel2})
        {
            FHitResult Hit;
            if(GetWorld()->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,Channel,FCollisionShape::MakeSphere(24.f),Query))
                Free=FMath::Min(Free,FMath::Max(0.,double(Hit.Distance)-5.));
        }
        if(Free>Clearance)
        {
            Clearance=Free;
            Best=Pivot+Arm*(Free/Length);
        }
        if(Clearance>Length*.64)break;
    }
    if(Clearance<1150.)
        Camera->SetRelativeLocationAndRotation(Cabin().Seat,Head);
    else
        Camera->SetRelativeLocationAndRotation(Best,(Pivot-Best).Rotation());
}
