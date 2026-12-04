#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyFlightDynamics.h"
#include "../SurveyMode.h"
#include "../SurveyTerrain.h"
#include "SurveyFlightFixture.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlightDynamicsTest,"StarProject.Flight.ThrustAndRollInertia",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FFlightDynamicsTest::RunTest(const FString&)
{
    double LastAcceleration=0.,LastBraking=DBL_MAX;
    for(double Height:{0.,8500.,45000.,3000000.})
    {
        const double Limit=ASurveyPawn::CruiseLimitMS(Height);
        FVector V(4200.,0,0);
        const double Initial=V.X;
        SurveyFlight::Thrust(V,FVector::ForwardVector,Limit,true,false,.25);
        const double Acceleration=(V.X-Initial)/25.;
        TestTrue(TEXT("Boost ramps up from manual speed"),V.X>Initial && V.X<Limit*100.);
        FVector Fine(Initial,0,0);FVector Distance=FVector::ZeroVector;
        for(int I=0;I<120;++I) Distance+=SurveyFlight::Thrust(Fine,FVector::ForwardVector,Limit,true,false,1./120.);
        FVector Coarse(Initial,0,0);
        const FVector Integrated=SurveyFlight::Thrust(Coarse,FVector::ForwardVector,Limit,true,false,1.);
        TestTrue(TEXT("Acceleration and distance agree across frame rates"),Fine.Equals(Coarse,.01) && Distance.Equals(Integrated,.02));
        V=FVector(25000.,0,0);
        SurveyFlight::Thrust(V,FVector::ForwardVector,Limit,false,false,.25);
        const double Braking=(25000.-V.X)/25.;
        TestTrue(TEXT("Releasing Shift bleeds speed while W stays held"),V.X>4200. && V.X<25000.);
        if(Height<=45000.)
            TestTrue(TEXT("Lower density increases acceleration and reduces braking"),Acceleration>LastAcceleration && Braking<LastBraking);
        LastAcceleration=Acceleration; LastBraking=Braking;
        AddInfo(FString::Printf(TEXT("Altitude %.0f m, cap %.1f m/s, boost %.1f m/s2, braking %.1f m/s2"),Height,Limit,Acceleration,Braking));
        for(int I=0;I<1000;++I) SurveyFlight::Thrust(V,FVector::ZeroVector,Limit,false,false,.025);
        TestTrue(TEXT("Neutral eventually arrests drift"),V.IsNearlyZero(.01));
    }
    double Rate=0.;
    const double Start=SurveyFlight::Roll(Rate,1,.1);
    TestTrue(TEXT("Roll input builds angular speed"),Rate>0. && Rate<90. && Start<9.);
    SurveyFlight::Roll(Rate,1,1.);
    double Coast=SurveyFlight::Roll(Rate,0,.1);
    TestTrue(TEXT("Releasing roll carries angle with falling angular speed"),Coast>0. && Rate>0. && Rate<90.);
    SurveyFlight::Roll(Rate,-1,.05);
    TestTrue(TEXT("Reversal brakes before changing sign"),Rate>0.);
    SurveyFlight::Roll(Rate,-1,1.);
    TestEqual(TEXT("Opposite roll reaches its rate limit"),Rate,-90.);
    SurveyFlight::Roll(Rate,0,1.);
    TestEqual(TEXT("Roll damps to rest"),Rate,0.);

    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Flight controller"),Pilot)) return false;
    AActor* Ship=nullptr;
    for(TActorIterator<AActor> It(World);It;++It)
        if(FindObjectFast<UProceduralMeshComponent>(*It,TEXT("SurveyVesselHull"))){Ship=*It;break;}
    if(!TestNotNull(TEXT("Flight hull"),Ship)) return false;
    auto Key=[PC](FKey K,bool Down){
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
    };
    auto LowAccel=MakeShared<double>(),LowBrake=MakeShared<double>();
    for(double Height:{2000.,45000.})
    {
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>(
            [=,this,Phase=0,Time=0.,StartSpeed=0.,PrevSpeed=0.,PrevDt=0.,Accum=0.,TimeMeasured=0.,
             PrevPos=FVector::ZeroVector,PrevFrame=FQuat::Identity]() mutable {
                const double Dt=World->GetDeltaSeconds();
                if(Phase==0){
                    Pilot->ResetDeveloperPosition();FSurveyFlightFixture::AtSeat(Pilot);Key(EKeys::F,true);
                    ++Phase;return false;
                }
                if(Phase==1){
                    Key(EKeys::F,false);
                    const FVector Up=FVector(.72,.68,-.14).GetSafeNormal();
                    PrevPos=Up*(SurveyTerrain::MeanRadius+Height*100.);
                    PrevFrame=FRotationMatrix::MakeFromZX(Up,FVector::YAxisVector).ToQuat();
                    Ship->SetActorLocationAndRotation(PrevPos,PrevFrame);
                    Pilot->SetActorLocationAndRotation(PrevPos,PrevFrame);
                    Key(EKeys::W,true);++Phase;return false;
                }
                const FVector Pos=Ship->GetActorLocation();
                const FQuat Frame=Ship->GetActorQuat();
                const double Speed=FVector::Dist(Pos,PrevPos)/FMath::Max(Dt*100.,1.e-6);
                const double Spin=FMath::RadiansToDegrees(PrevFrame.AngularDistance(Frame))/FMath::Max(Dt,1.e-6);
                PrevPos=Pos;PrevFrame=Frame;Time+=Dt;
                if(Phase==2 && Time>=.55){
                    StartSpeed=Speed;
                    TestTrue(TEXT("Settled body-forward input"),FMath::IsNearlyEqual(StartSpeed,42.,.3));
                    Key(EKeys::LeftShift,true);Key(EKeys::Q,true);++Phase;Time=0.;
                }
                else if(Phase==3 && Time>=1.35){
                    const double Accel=(Speed-StartSpeed)/FMath::Max(Time-.5*Dt,1.e-6);
                    TestTrue(TEXT("Manual boost builds speed and Q reaches commanded rate"),Accel>45. && Spin>85. && Spin<95.);
                    if(Height==2000.) *LowAccel=Accel;
                    else TestTrue(TEXT("Real high-altitude boost exceeds low-altitude boost"),Accel>*LowAccel*1.5);
                    Key(EKeys::LeftShift,false);Key(EKeys::Q,false);++Phase;Time=0.;
                    AddInfo(FString::Printf(TEXT("Actual %.0f m: hold Shift + W, acceleration %.2f m/s2; Q %.2f deg/s"),Height,Accel,Spin));
                }
                else if(Phase==4){
                    // Two neighbouring frame-average speeds are spaced by half of each frame.
                    if(Time>Dt+.001){
                        Accum+=PrevSpeed-Speed;
                        TimeMeasured+=.5*(PrevDt+Dt);
                    }
                    if(Time>=.23){
                        const double Brake=Accum/FMath::Max(TimeMeasured,1.e-6);
                        TestTrue(TEXT("Boost release coasts above manual speed with W held"),Brake>40. && Speed>42.);
                        TestTrue(TEXT("Roll keeps moving and slows after Q release"),Spin>10. && Spin<85.);
                        if(Height==2000.) *LowBrake=Brake;
                        else TestTrue(TEXT("Real upper-atmosphere braking is weaker"),Brake<*LowBrake*.7);
                        AddInfo(FString::Printf(TEXT("Actual %.0f m: release Shift, braking %.2f m/s2; remaining roll %.2f deg/s"),Height,Brake,Spin));
                        Key(EKeys::W,false);Pilot->ResetDeveloperPosition();return true;
                    }
                }
                PrevSpeed=Speed;PrevDt=Dt;
                return false;
            }));
    }
    return true;
}
#endif
