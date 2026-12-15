#include "SurveyMode.h"
#include "SurveyOrbitalStation.h"
#include "StationCity.h"
#include "StationResidence.h"

void ASurveyPawn::SyncLocalPassenger()
{
    if(WheelRegion!=MeridianHabitat::HabitatA || !OrbitalStation->City->Ready()) {
        WestCoach=INDEX_NONE;return;
    }
    const auto& Line=OrbitalStation->City->WestLine;
    const FTransform Pose=Line.Pose();
    if(WestCoach==INDEX_NONE) {
        // Normal boarding is gated by the two physical sliding doors. A
        // developer jump can also place us inside a moving or closing car.
        const FVector P=Pose.InverseTransformPosition(WheelEye);
        WestCoach=FGinkgoLine::Coach(P*.01);
        if(WestCoach==INDEX_NONE)return;
        CoachEye=P;CoachFacing=Pose.InverseTransformVectorNoScale(WheelHeading);
        const auto Motion=OrbitalStation->PassengerFrame(WheelRegion).ToSystem({WheelEye,PersonVelocity});
        PersonVelocity=OrbitalStation->PassengerFrame(WheelRegion,true).ToLocal(Motion).VelocityCmPerSecond;
        PersonVelocity.Z=JumpSpeed;
        bBootPlanted=false;
    }
    // Both passenger and mesh are derived from this tick's pose. No velocity
    // integration in world space, no dependence on the previous camera sample.
    WheelEye=Pose.TransformPosition(CoachEye);
    WheelHeading=Pose.TransformVectorNoScale(CoachFacing);
}

void ASurveyPawn::WalkLocalCoach(APlayerController& PC,FVector Move,double Dt,bool Controls)
{
    using namespace GinkgoStreet;
    auto& Line=OrbitalStation->City->WestLine;
    const auto Pose=Line.Pose();
    const auto Up=Pose.GetUnitAxis(EAxis::Z);
    const double Tilt=FMath::DegreesToRadians(Pitch);
    const bool Seated=!OrbitalStation->Residence->SavedState().Seat.IsNone();
    bCoachSeatInReach=false;
    if(Controls && Line.Open(Line.At)) {
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
        static_assert(UE_ARRAY_COUNT(Keys)==Stops);
        for(int I=0;I<Stops;++I)if(PC.WasInputKeyJustPressed(Keys[I])) {
            if(I==Line.At)Report(TEXT("Already at this stop"));
            else if(FGinkgoLine::InThreshold(CoachEye*.01))Report(TEXT("Step clear of the door"));
            else Line.Request(I);
        }
    }
    if(Controls && UseResidence(PC,1,WheelEye,WheelHeading*FMath::Cos(Tilt)+Up*FMath::Sin(Tilt))) {
        CoachEye=Pose.InverseTransformPosition(WheelEye);
        CoachFacing=Pose.InverseTransformVectorNoScale(WheelHeading);
        return;
    }
    if(Seated){PersonVelocity=FVector::ZeroVector;JumpSpeed=0.;return;}
    // The floor and seat banks are rigid in car coordinates. Constrain the
    // standing capsule there, including at low frame rates and during braking.
    const FVector Along=Pose.InverseTransformVectorNoScale(Move);
    const double Y0=100.*(WestCoach?SecondCarY:FirstCarY);
    constexpr double X=100.*LocalRailX;
    constexpr double Floor=175.+LocalFloor*100.+.4;
    const double Accel=100.*OrbitalStation->City->LongitudinalAcceleration(true);
    const int Steps=FMath::Max(1,FMath::CeilToInt(30.*Dt));
    for(int I=0;I<Steps;++I) {
        const double Step=Dt/Steps;
        const FVector Start=CoachEye;
        if(CoachEye.Z<=Floor+.01 && JumpSpeed<=0.)PersonVelocity=Along*320.;
        else PersonVelocity.Y-=Accel*Step;
        const bool Open=Line.Open(Line.At);
        const double Y=FMath::Clamp(CoachEye.Y+PersonVelocity.Y*Step,Y0-738.,Y0+738.);
        // The vestibule is usable even with the doors shut. Retain the last
        // valid lateral position when brushing a jamb, never snap to the aisle.
        if(CoachEye.X>=X-47. || Line.Door(.01*Y,.32))CoachEye.Y=Y;
        const bool Door=Line.Door(.01*CoachEye.Y,.32);
        const double Limit=Door?(Open?X-196.:X-79.):X-47.;
        CoachEye.X=FMath::Clamp(CoachEye.X+PersonVelocity.X*Step,FMath::Min(CoachEye.X,Limit),X+47.);
        FSurveyGravity::MoveOnDeck(CoachEye.Z,JumpSpeed,Floor,Door?214.:233.,
            Controls && I==0 && PC.WasInputKeyJustPressed(EKeys::SpaceBar),Step);
        if(Step>0.)PersonVelocity=(CoachEye-Start)/Step;
        PersonVelocity.Z=JumpSpeed;
    }
    CoachFacing=Pose.InverseTransformVectorNoScale(WheelHeading);
    WheelEye=Pose.TransformPosition(CoachEye);
    if(Line.Open(Line.At) && CoachEye.X<SillEnd*100.) {
        // Match the same inclined support as the platform walker on the
        // frame we leave the car, instead of spending a frame in free fall.
        const double T=FMath::Clamp((CoachEye.X*.01-SillStart)/(SillEnd-SillStart),0.,1.);
        if(JumpSpeed==0.) {
            CoachEye.Z=175.+100.*SillHeight*T;
            WheelEye=Pose.TransformPosition(CoachEye);
        }
        const auto Motion=OrbitalStation->PassengerFrame(WheelRegion,true).ToSystem({CoachEye,PersonVelocity});
        PersonVelocity=OrbitalStation->PassengerFrame(WheelRegion).ToLocal(Motion).VelocityCmPerSecond;
        WestCoach=INDEX_NONE;bBootPlanted=false;
        OrbitalStation->Residence->HandLabel(1,nullptr,WheelEye,{});
    }
    PublishStationEye();
}
