#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyOrbitalStation.h"
#include "../MeridianHabitat.h"
#include "../MeridianCity.h"
#include "../SurveyCoordinates.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovingFramesTest,"StarProject.Physics.MovingFrames",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FMovingFramesTest::RunTest(const FString&)
{
    TActorIterator<ASurveyOrbitalStation> Station(GEngine->GameViewport->GetWorld());
    if(!Station) {AddError(TEXT("Missing Meridian Station"));return false;}
    const double Rate=MeridianHabitat::Rate();
    constexpr double Radius=194800., EyeR=Radius-175.;
    const double Period=2.*UE_DOUBLE_PI/Rate;
    TestEqual(TEXT("Wheel gravity (m/s2)"),Rate*Rate*Radius*.01,9.81,1.e-9);
    TestEqual(TEXT("Wheel period (s)"),Period,88.54,.02);
    FString Csv=TEXT("case,region,fps,hitch_s,turn,elapsed_s,position_error_cm,velocity_error_cm_s,walk_cm_s,tangent_cm_s,landing_arc_cm,analytic_arc_cm\n");
    const FSurveyFlightState Walker{{141.,92.,179.},{-78.,120.,5.}};
    double MaxP=0.,MaxV=0.;
    for(int Region : {int(INDEX_NONE),0,1,2,MeridianCity::PassengerRegion,4}) {
        const FSurveyBodyFrame Carrier=Station->PassengerFrame(Region==4?1:Region,Region==4);
        const auto System=Carrier.ToSystem(Walker);
        const auto Back=Carrier.ToLocal(System);
        const double P=(Back.PositionCm-Walker.PositionCm).Size();
        const double V=(Back.VelocityCmPerSecond-Walker.VelocityCmPerSecond).Size();
        MaxP=FMath::Max(P,MaxP);MaxV=FMath::Max(V,MaxV);
        Csv+=FString::Printf(TEXT("transfer,%d,0,0,0,0,%.12f,%.12f,0,0,0,0\n"),Region,P,V);
    }
    TestTrue(TEXT("Station/lift/wheels/cars pure transfer tolerance"),MaxP<=1. && MaxV<=1.);
    const FVector Omega(-Rate,0.,0.);
    const auto Rotor=FSurveyBodyFrame::FromPose(FTransform::Identity,{},Omega);
    const FSurveyFlightState Planted{{0.,EyeR,0.},{}};
    TestEqual(TEXT("Tangential release at eye height in cm/s"),Rotor.ToSystem(Planted).VelocityCmPerSecond.Z,-Rate*EyeR,1.e-7);

    // Compare a nested travelling car to a point differentiated in system axes.
    const auto Point=[&](double T){
        const FTransform Coach=MeridianCity::RailFrame(.25+.014*T);
        const FQuat Rotation(FVector::XAxisVector,-Rate*T);
        return Rotation.RotateVector(Coach.TransformPosition(Walker.PositionCm+Walker.VelocityCmPerSecond*T));
    };
    const FTransform Coach=MeridianCity::RailFrame(.25);
    const FVector Spin(.014*UE_DOUBLE_PI,0.,0.);
    const auto Car=Rotor.Child(FSurveyBodyFrame::FromPose(Coach,Spin^Coach.GetLocation(),Spin));
    const double CarV=(Car.ToSystem(Walker).VelocityCmPerSecond-(Point(.0001)-Point(-.0001))/.0002).Size();
    TestTrue(TEXT("Nested coach carries both rotation rates once"),CarV<=1.);
    for(int Hz : {120,60,30,15,0}) {
        auto Step=[&](int I){return Hz?1./Hz:I==2?.2:1./60.;};
        auto Local=Planted;
        double T=0.;
        int StepIndex=0;
        double Peak=0.,PeakV=0.;
        for(int Turn=1;Turn<=10;++Turn) {
            const double Limit=Period*Turn;
            while(T<Limit) {
                T=FMath::Min(Limit,T+Step(StepIndex++));
                const auto Rotating=FSurveyBodyFrame::FromPose(
                    FTransform(FQuat(FVector::XAxisVector,-Rate*T),Station->GetActorLocation()),{},Omega);
                Local=Rotating.ToLocal(Rotating.ToSystem(Local));
                Peak=FMath::Max(Peak,(Local.PositionCm-Planted.PositionCm).Size());
                PeakV=FMath::Max(PeakV,Local.VelocityCmPerSecond.Size());
            }
            Csv+=FString::Printf(TEXT("supported,1,%d,%.1f,%d,%.9f,%.12f,%.12f,0,%.8f,0,0\n"),
                Hz?Hz:60,Hz?0.:.2,Turn,T,Peak,PeakV,-Rate*EyeR);
        }
        TestTrue(TEXT("Ten rotations with standing passenger under 1 cm and 1 cm/s"),Peak<=1. && PeakV<=1.);
        for(double Walk : {-560.,0.,560.}) {
            constexpr double Jump=450.;
            const double Tangent=Walk-Rate*EyeR;
            const double Touch=2.*EyeR*Jump/(Jump*Jump+Tangent*Tangent);
            const double Expected=EyeR*(Rate*Touch+FMath::Atan2(Tangent*Touch,EyeR-Jump*Touch));
            FSurveyFlightState Free{Planted.PositionCm,{0.,-Jump,Walk}};
            T=0.;StepIndex=0;
            while(T<Touch) {
                const double Dt=FMath::Min(Touch-T,Step(StepIndex++));
                Free=Rotor.Drift(Free,Dt);
                T+=Dt;
            }
            const double Arc=EyeR*FMath::Atan2(Free.PositionCm.Z,Free.PositionCm.Y);
            const double P=FVector2D(Arc-Expected,Free.PositionCm.Size()-EyeR).Size();
            const auto End=FSurveyBodyFrame::FromPose(FTransform(FQuat(FVector::XAxisVector,-Rate*T)),{},Omega);
            const double V=(End.ToSystem(Free).VelocityCmPerSecond-FVector(0.,-Jump,Tangent)).Size();
            TestTrue(TEXT("Inertial jump lands at analytic arc without extra rotation"),P<=1. && V<=1.);
            Csv+=FString::Printf(TEXT("jump,1,%d,%.1f,0,%.9f,%.12f,%.12f,%.1f,%.8f,%.8f,%.8f\n"),
                Hz?Hz:60,Hz?0.:.2,T,P,V,Walk,Tangent,Arc,Expected);
        }
        AddInfo(FString::Printf(TEXT("Ten turns %d Hz, hitch %.1f, peak %.9g cm, %.9g cm/s"),
            Hz?Hz:60,Hz?0.:.2,Peak,PeakV));
    }
    FString Output;
    if(FParse::Value(FCommandLine::Get(),TEXT("PhysicsOutput="),Output))
        TestTrue(TEXT("Frame evidence"),FFileHelper::SaveStringToFile(Csv,*(Output/TEXT("frames.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    return true;
}
#endif
