#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyTerrain.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace
{
void Button(APlayerController* PC,FKey Key,bool Down)
{
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
}

void Aim(ASurveyPawn* Pilot,int Beacon)
{
    const FVector Direction=(Pilot->BeaconPosition(Beacon)-Pilot->ShipPosition()).GetSafeNormal();
    for(TActorIterator<AActor> It(Pilot->GetWorld());It;++It)
        if(FindObjectFast<UProceduralMeshComponent>(*It,TEXT("SurveyVesselHull")))
        {
            It->SetActorRotation(FRotationMatrix::MakeFromX(Direction).ToQuat());
            break;
        }
}

// Sample every game frame from B press through release at the destination.
class FQuantumLeg : public IAutomationLatentCommand
{
public:
    FQuantumLeg(FAutomationTestBase* Test,ASurveyPawn* Pilot,int Beacon)
        : Test(Test),Pilot(Pilot),Beacon(Beacon) {}
    bool Update() override
    {
        auto* PC=CastChecked<APlayerController>(Pilot->GetController());
        const FVector Position=Pilot->ShipPosition();
        const double Now=Pilot->GetWorld()->GetTimeSeconds();
        if(Start<0.){Start=Now;Previous=Position;Aim(Pilot,Beacon);Button(PC,EKeys::B,true);}
        const auto Phase=Pilot->QuantumPhase();
        if(Phase==EQuantumPhase::Calibrating && Calibration<0.){Calibration=Now;Button(PC,EKeys::B,false);}
        if(Phase==EQuantumPhase::Ready && Ready<0.)
        {
            Ready=Now;Button(PC,EKeys::LeftMouseButton,true);
            Test->TestTrue(TEXT("Calibration takes 5 to 7 seconds"),Calibration>0. && Ready-Calibration>=5.9 && Ready-Calibration<6.2);
        }
        if((Phase==EQuantumPhase::Aligning || Phase==EQuantumPhase::Travelling) && Committed<0.)
        {
            Committed=Now;
            Button(PC,EKeys::LeftMouseButton,false);
            Test->TestTrue(TEXT("Launch takes a deliberate hold"),Committed-Ready>=.98 && Committed-Ready<1.2);
        }
        if(Phase==EQuantumPhase::Travelling && Travel<0.) Travel=Now;
        const double Step=FVector::Distance(Previous,Position);
        // The handoff frame can contain both the last part of the turn and the first part of travel.
        if(Phase==EQuantumPhase::Travelling && PreviousPhase==EQuantumPhase::Travelling && Now>SampleTime)
        {
            const double Interval=Now-SampleTime;
            LastSpeed=Step*.01/Interval;
            if(SampledSeconds==0.) FirstSpeed=LastSpeed;
            SampledMetres+=Step*.01;
            SampledSeconds+=Interval;
        }
        SampleTime=Now;
        PreviousPhase=Phase;
        if(Step>0.1){++MovingFrames;MaxStep=FMath::Max(MaxStep,Step);}
        if(MovingFrames==60 && !Captured && Beacon==ASurveyPawn::StationBeacon)
        {
            FScreenshotRequest::RequestScreenshot(TEXT("QuantumOutbound.png"),false,false);
            Captured=true;
        }
        Previous=Position;
        if(Phase==EQuantumPhase::Idle && Travel>0.)
        {
            const double Range=FVector::Distance(Position,Pilot->BeaconPosition(Beacon))/1.e5;
            Test->AddInfo(FString::Printf(TEXT("Beacon %d: calibration %.2fs; travel %.2fs; %d moving frames; max step %.3f km; release %.3f km"),
                Beacon,Ready-Calibration,Now-Travel,MovingFrames,MaxStep/1.e5,Range));
            Test->TestTrue(TEXT("Releases 15 km from live destination"),FMath::IsNearlyEqual(Range,15.,.08));
            Test->TestTrue(TEXT("In-system transit takes 10 to 15 seconds"),Now-Travel>=10. && Now-Travel<=15.);
            const double Cruise=SampledMetres/FMath::Max(SampledSeconds,1.e-6);
            Test->AddInfo(FString::Printf(TEXT("Observed quantum speed, first / mean / last full frame: %.1f / %.1f / %.1f m/s"),
                FirstSpeed,Cruise,LastSpeed));
            Test->TestTrue(TEXT("Launch and final approach both travel at cruise speed"),Cruise>0. &&
                FMath::IsNearlyEqual(FirstSpeed,Cruise,.01*Cruise) && FMath::IsNearlyEqual(LastSpeed,Cruise,.01*Cruise));
            Test->TestTrue(TEXT("Continuous travel with manual control restored"),MovingFrames>30 && MaxStep<1.e7 && Pilot->IsFlying());
            return true;
        }
        if(Now-Start>55.)
        {
            Button(PC,EKeys::B,false);
            Test->AddError(TEXT("Quantum route did not finish in time"));
            return true;
        }
        return false;
    }
private:
    FAutomationTestBase* Test;
    ASurveyPawn* Pilot;
    int Beacon,MovingFrames=0;
    double Start=-1.,Calibration=-1.,Ready=-1.,Committed=-1.,Travel=-1.,MaxStep=0.;
    EQuantumPhase PreviousPhase=EQuantumPhase::Idle;
    double SampleTime=0.,SampledSeconds=0.,SampledMetres=0.,FirstSpeed=0.,LastSpeed=0.;
    FVector Previous=FVector::ZeroVector;
    bool Captured=false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuantumTrip,"StarProject.Flight.QuantumRoundTrip",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FQuantumTrip::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Flight controls"),Pilot)) return false;
    TestEqual(TEXT("Sea level cruise m/s"),Pilot->CruiseLimitMS(0.),290.,.001);
    TestEqual(TEXT("Vacuum cruise m/s"),Pilot->CruiseLimitMS(3.e6),1000.,.001);
    TestTrue(TEXT("Intermediate cruise falls on descent"),Pilot->CruiseLimitMS(100000)>Pilot->CruiseLimitMS(10000) && Pilot->CruiseLimitMS(10000)>290.);
    // Holds, calibration and the distance samples all use the game clock.
    // Wall-clock delays silently change the input sequence under -benchmark.
    auto After=[World](float Dt,TFunction<void()> F){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>(
            [World,Dt,F=MoveTemp(F),Start=-1.]() mutable {
                const double Now=World->GetTimeSeconds();
                if(Start<0.)Start=Now;
                if(Now-Start+1.e-5<Dt)return false;
                F();return true;
            }));
    };
    Pilot->ResetDeveloperPosition(); FSurveyFlightFixture::AtSeat(Pilot);Button(PC,EKeys::F,true);
    After(.2f,[=]{Button(PC,EKeys::F,false);});
    auto StartRadius=MakeShared<double>();
    auto StartTime=MakeShared<double>();
    const FVector Basin=FVector(.89,.42,-.17).GetSafeNormal();
    for(bool Vacuum : {false,true})
    {
        After(.1f,[=]{
            const double Radius=Vacuum ? SurveyTerrain::MeanRadius+3.e8 : SurveyTerrain::GroundRadius(Basin)+3000.;
            Pilot->SetActorLocation(Basin*Radius);
            // Seed a level test craft so its body-up thrust follows the altitude column.
            for(TActorIterator<AActor> It(World);It;++It)
                if(FindObjectFast<UProceduralMeshComponent>(*It,TEXT("SurveyVesselHull")))
                {
                    It->SetActorRotation(FRotationMatrix::MakeFromZX(Basin,FVector::UpVector).ToQuat());
                    break;
                }
            Button(PC,EKeys::SpaceBar,true);Button(PC,EKeys::LeftShift,true);
        });
        After(.12f,[=]{FScreenshotRequest::RequestScreenshot(Vacuum?TEXT("HUDVacuum.png"):TEXT("HUDAir.png"),false,false);});
        // Capture outside the timed interval so screenshot readback cannot stall a sampled frame.
        After(5.9f,[=]{*StartRadius=Pilot->ShipPosition().Size();*StartTime=World->GetTimeSeconds();});
        After(.45f,[=,this]{
            const double Speed=(Pilot->ShipPosition().Size()-*StartRadius)*.01/(World->GetTimeSeconds()-*StartTime);
            AddInfo(FString::Printf(TEXT("Measured manual cruise %.2f m/s at datum altitude %.0f m"),Speed,
                (*StartRadius-SurveyTerrain::MeanRadius)*.01));
            const double Expected=Pilot->CruiseLimitMS(((*StartRadius+Pilot->ShipPosition().Size())*.5-SurveyTerrain::MeanRadius)*.01);
            TestTrue(TEXT("Settled Shift speed tracks the cap at the measured altitude"),FMath::IsNearlyEqual(Speed,Expected,4.));
            Button(PC,EKeys::SpaceBar,false);Button(PC,EKeys::LeftShift,false);
        });
    }
    After(.2f,[=]{
        const FVector City=Pilot->BeaconPosition(ASurveyPawn::CityBeacon);
        Pilot->SetActorLocation(City+City.GetSafeNormal()*60000.);
        Pilot->Destination=ASurveyPawn::StationBeacon;
        Button(PC,EKeys::B,true);});
    After(.25f,[=]{Button(PC,EKeys::B,false);});
    After(.2f,[=,this]{TestTrue(TEXT("Tap does not engage"),Pilot->QuantumPhase()==EQuantumPhase::Idle);Button(PC,EKeys::B,true);});
    After(2.2f,[=,this]{TestTrue(TEXT("One hold engages only once"),Pilot->QuantumPhase()==EQuantumPhase::Calibrating);Button(PC,EKeys::B,false);});
    After(.15f,[=]{Button(PC,EKeys::B,true);});
    After(1.3f,[=,this]{Button(PC,EKeys::B,false);TestTrue(TEXT("Hold cancels calibration"),Pilot->QuantumPhase()==EQuantumPhase::Idle);});
    After(.2f,[=]{Button(PC,EKeys::B,true);});
    After(1.2f,[=]{
        Button(PC,EKeys::B,false);
        Pilot->SetActorLocation(Pilot->ShipPosition().GetSafeNormal()*(SurveyTerrain::MeanRadius+980000.));
        Aim(Pilot,ASurveyPawn::StationBeacon);
    });
    After(1.f,[=,this]{
        TestEqual(TEXT("Aligned beacon remains inhibited below 10 km"),Pilot->CalibrationFraction(),0.);
        FScreenshotRequest::RequestScreenshot(TEXT("HUDLowAltitude.png"),false,false);
        Button(PC,EKeys::W,true);Button(PC,EKeys::LeftShift,true);
    });
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>(
        [Pilot,Elapsed=0.]() mutable {
            Elapsed+=Pilot->GetWorld()->GetDeltaSeconds();
            return Pilot->ShipPosition().Size()>SurveyTerrain::MeanRadius+104.e4 || Elapsed>8.;
        }));
    After(.4f,[=,this]{
        Button(PC,EKeys::W,false);Button(PC,EKeys::LeftShift,false);
        TestTrue(TEXT("Climbing through the floor resumes aligned calibration"),Pilot->CalibrationFraction()>0.);
        TestTrue(TEXT("Turn into clear sky after climbing"),FSurveyFlightFixture::AimAtEmptySky(Pilot));
    });
    auto Partial=MakeShared<double>();
    After(.25f,[=]{*Partial=Pilot->CalibrationFraction();Button(PC,EKeys::W,true);});
    auto PrepPosition=MakeShared<FVector>();
    After(.15f,[=]{*PrepPosition=Pilot->ShipPosition();});
    After(.5f,[=,this]{
        Button(PC,EKeys::W,false);
        TestEqual(TEXT("Off-axis calibration is paused"),Pilot->CalibrationFraction(),*Partial);
        TestTrue(TEXT("Manual flight remains available in preparation"),FVector::Dist(*PrepPosition,Pilot->ShipPosition())>100.);
        Aim(Pilot,ASurveyPawn::StationBeacon);
    });
    After(2.f,[=,this]{
        FScreenshotRequest::RequestScreenshot(TEXT("HUDCalibration.png"),false,false);
        *Partial=Pilot->CalibrationFraction();
        TestTrue(TEXT("Turn away without acquiring another beacon"),FSurveyFlightFixture::AimAtEmptySky(Pilot));
    });
    After(.6f,[=,this]{
        TestTrue(TEXT("Turning away retains partial progress"),*Partial>.25 && FMath::IsNearlyEqual(*Partial,Pilot->CalibrationFraction(),.02));
        Aim(Pilot,ASurveyPawn::StationBeacon);Button(PC,EKeys::LeftMouseButton,true);
    });
    After(6.f,[=,this]{
        AddInfo(FString::Printf(TEXT("Pre-held LMB, drive phase %d, calibration %.4f, key %d, datum %.2f"),
            int(Pilot->QuantumPhase()),Pilot->CalibrationFraction(),PC->IsInputKeyDown(EKeys::LeftMouseButton),
            Pilot->EnvironmentAt(Pilot->ShipPosition()).DatumM));
        TestTrue(TEXT("LMB held before READY cannot launch"),Pilot->QuantumPhase()==EQuantumPhase::Ready);
        FScreenshotRequest::RequestScreenshot(TEXT("HUDReady.png"),false,false);Button(PC,EKeys::LeftMouseButton,false);
    });
    After(.15f,[=]{Button(PC,EKeys::LeftMouseButton,true);});
    After(.25f,[=]{Button(PC,EKeys::LeftMouseButton,false);});
    After(.25f,[=,this]{TestTrue(TEXT("Short click stays ready"),Pilot->QuantumPhase()==EQuantumPhase::Ready);Button(PC,EKeys::LeftMouseButton,true);});
    After(1.3f,[=,this]{TestTrue(TEXT("Hold launches"),Pilot->QuantumPhase()==EQuantumPhase::Travelling);Button(PC,EKeys::LeftMouseButton,false);Button(PC,EKeys::B,true);});
    auto Cancelled=MakeShared<FVector>();
    After(1.2f,[=,this]{Button(PC,EKeys::B,false);*Cancelled=Pilot->ShipPosition();TestTrue(TEXT("Hold drops out during travel"),Pilot->QuantumPhase()==EQuantumPhase::Idle);});
    After(.3f,[=,this]{TestTrue(TEXT("Cancelled vessel stays in place"),Cancelled->Equals(Pilot->ShipPosition(),.5));});
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FQuantumLeg>(this,Pilot,ASurveyPawn::StationBeacon));
    After(.15f,[]{});
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FQuantumLeg>(this,Pilot,ASurveyPawn::CityBeacon));
    After(.15f,[=]{Pilot->ResetDeveloperPosition(); FSurveyFlightFixture::AtSeat(Pilot);Pilot->Destination=0;});
    return true;
}
#endif
