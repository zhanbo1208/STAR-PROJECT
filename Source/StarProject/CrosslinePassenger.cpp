#include "SurveyMode.h"
#include "StationCity.h"
#include "SurveyOrbitalStation.h"

bool ASurveyPawn::TickCrossline(APlayerController& PC,float Dt)
{
    auto& City=*OrbitalStation->City;
    if(PC.WasInputKeyJustPressed(EKeys::F5))WriteCheckpoint();
    if(PC.WasInputKeyJustPressed(EKeys::F9) && ContinueCheckpoint())return true;
    float Dx,Dy;PC.GetInputMouseDelta(Dx,Dy);
    WheelHeading=FVector::VectorPlaneProject(WheelHeading,FVector::ZAxisVector).GetSafeNormal(UE_SMALL_NUMBER,FVector::XAxisVector);
    WheelHeading=WheelHeading.RotateAngleAxis(Dx*.16,FVector::ZAxisVector);Pitch=FMath::Clamp(Pitch+Dy*.16,-85.,85.);
    const FVector Move=(WheelHeading*(int(PC.IsInputKeyDown(EKeys::W))-int(PC.IsInputKeyDown(EKeys::S)))+
        (FVector::ZAxisVector^WheelHeading)*(int(PC.IsInputKeyDown(EKeys::D))-int(PC.IsInputKeyDown(EKeys::A)))).GetClampedToMaxSize(1.);
    const bool Open=City.OpenAt(City.At);
    const bool Jump=PC.WasInputKeyJustPressed(EKeys::SpaceBar);
    const int Steps=FMath::Max(1,FMath::CeilToInt(30.*Dt));
    const double Step=Dt/Steps;
    const double Accel=100.*City.LongitudinalAcceleration(false);
    for(int I=0;I<Steps;++I) {
        // Slide along a jamb/seat end instead of snapping sideways by the
        // entire depth of the doorway or the seat bank on diagonal input.
        const FVector Start=WheelEye;
        if(WheelEye.Z<=175.01 && JumpSpeed<=0.)PersonVelocity=Move*290.;
        else PersonVelocity.Y-=Accel*Step;
        const double SideLimit=WheelEye.X< -177.?102.:WheelEye.X>57.?252.:631.;
        WheelEye.Y=FMath::Clamp(WheelEye.Y+PersonVelocity.Y*Step,-SideLimit,SideLimit);
        const bool Door=Open && FMath::Abs(WheelEye.Y)<=102.;
        WheelEye.X=FMath::Clamp(WheelEye.X+PersonVelocity.X*Step,
            Door?-264.:-177.,FMath::Abs(WheelEye.Y)>252.?57.:156.);
        FSurveyGravity::MoveOnDeck(WheelEye.Z,JumpSpeed,175.,WheelEye.X< -155.?260.:274.,Jump && I==0,Step);
        if(Step>0.)PersonVelocity=(WheelEye-Start)/Step;
        PersonVelocity.Z=JumpSpeed;
        if(Door && WheelEye.X<=-248.)break;
    }
    PublishStationEye();
    if(Open && WheelEye.X<=-248.) {BoardStationFrame(City.At);return true;}
    if(Open && PC.WasInputKeyJustPressed(EKeys::F)) {
        if(MeridianCity::InCrosslineDoor(WheelEye*.01))Report(TEXT("Step clear of the doors"));
        else City.Depart();
    }
    return true;
}
