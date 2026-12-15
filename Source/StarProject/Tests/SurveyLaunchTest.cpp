#include "../SurveyLaunch.h"
#include "../SurveyMode.h"
#include "../MeridianBerth.h"
#include "../SurveyOrbitalStation.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/BodySetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyLaunchTest,"StarProject.Flight.SurveyLaunch",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyLaunchTest::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Survey pilot"),Pilot)) return false;
    Pilot->ResetDeveloperPosition();
    if(Pilot->IsSurveyLaunch())Pilot->ChangeVessel();
    if(!TestTrue(TEXT("Hangar permits ship selection"),Pilot->CanChangeVessel()))return false;

    const bool Evidence=FParse::Param(FCommandLine::Get(),TEXT("LaunchEvidence"));
    auto* View=Evidence?World->SpawnActor<ACameraActor>():nullptr;
    auto After=[](float Time,TFunction<void()> Fn){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Fn),Time));
    };
    auto Input=[PC](FKey Key,bool Down){
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
    };
    auto Tap=[=](FKey Key){
        After(.06f,[=]{ Input(Key,true); });
        After(.08f,[=]{ Input(Key,false); });
    };
    auto Local=[Pilot]{return Pilot->Ship->GetActorTransform().InverseTransformPosition(Pilot->GetActorLocation());};
    auto Walk=[=,this](FKey Key,const TCHAR* Label,TFunction<bool()> Done,double Limit=6.){
        After(.05f,[=]{Input(Key,true);});
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>(
            [=,this,Elapsed=0.]() mutable {
                Elapsed+=World->GetDeltaSeconds();
                if(!Done() && Elapsed<Limit)return false;
                Input(Key,false);
                TestTrue(FString(Label)+TEXT(" at ")+Local().ToString(),Done());
                UE_LOG(LogTemp,Display,TEXT("Survey Launch   %s   %s"),Label,*Local().ToString());
                return true;
            }));
    };
    auto Capture=[=](const TCHAR* Name,FVector Camera=FVector::ZeroVector,FVector Aim=FVector::ZeroVector){
        if(!Evidence)return;
        if(!Camera.IsZero())After(.05f,[=]{
            const auto Hull=Pilot->Ship->GetActorTransform();
            View->GetCameraComponent()->SetFieldOfView(65.f);
            View->SetActorLocationAndRotation(Hull.TransformPosition(Camera),Hull.GetRotation()*(Aim-Camera).Rotation().Quaternion());
            PC->SetViewTarget(View);
        });
        After(.6f,[=]{FScreenshotRequest::RequestScreenshot(FString(Name),FString(Name)==TEXT("LaunchMenu"),false);});
        After(.15f,[=]{PC->SetViewTarget(Pilot);});
    };

    Pilot->OpenNavigation();
    Capture(TEXT("LaunchMenu"));
    After(.1f,[this,Pilot]{
        TestTrue(TEXT("Select Survey Launch from the navigation panel"),Pilot->ChangeVessel());
        Pilot->CloseNavigation();
        if(!TestNotNull(TEXT("Launch actor"),Pilot->Launch.Get()))return;
        auto* Airframe=FindObjectFast<UStaticMeshComponent>(Pilot->Ship,TEXT("Airframe"));
        if(!TestNotNull(TEXT("PR airframe"),Airframe) || !TestNotNull(TEXT("Cooked shell"),Airframe->GetStaticMesh().Get()))return;
        TestEqual(TEXT("Exterior material slots"),Airframe->GetNumMaterials(),23);
        TestEqual(TEXT("Imported convexes"),Airframe->GetStaticMesh()->GetBodySetup()->AggGeom.ConvexElems.Num(),54);
        TInlineComponentArray<UStaticMeshComponent*> Parts(Pilot->Launch);
        for(auto* Part:Parts)TestNotNull(*Part->GetName(),Part->GetStaticMesh().Get());
        TestTrue(TEXT("Launch is resting on four feet"),Pilot->IsShipLanded());
        for(int I=0;I<MeridianBerth::PortCount;++I)
        {
            const FTransform Pose=MeridianBerth::DockedPose(I,true);
            TestTrue(TEXT("Starboard collar mates at the station sill"),
                MeridianBerth::Measure(I,FTransform::Identity,Pose,FVector::ZeroVector,true).CanLatch());
        }
    });
    After(.35f,[this,Pilot]{
        const auto Hull=Pilot->Ship->GetActorTransform();
        FHitResult Hit;
        TestTrue(TEXT("Solid pressure hull"),Pilot->GetWorld()->LineTraceSingleByChannel(Hit,
            Hull.TransformPosition({-370.,510.,0.}),Hull.TransformPosition({-370.,0.,0.}),ECC_GameTraceChannel2) &&
            Hit.GetActor()==Pilot->Ship);
    });
    Capture(TEXT("LaunchExterior"),{1580.,1980.,650.},{-70.,0.,-25.});
    Capture(TEXT("LaunchApproach"));
    Walk(EKeys::W,TEXT("Walk to starboard stair"),[=]{return Local().Y<510.;});
    Tap(EKeys::F);
    After(2.5f,[this,Pilot]{
        TestTrue(TEXT("Hatch and steps deployed"),Pilot->AccessPose>=Pilot->FullTravel-.01f);
        const auto Hull=Pilot->Ship->GetActorTransform();
        FHitResult Hit;
        TestTrue(TEXT("Walkable first tread"),Pilot->GetWorld()->LineTraceSingleByChannel(Hit,
            Hull.TransformPosition({87.5,410.,-160.}),Hull.TransformPosition({87.5,410.,-220.}),ECC_GameTraceChannel3) &&
            Hit.GetActor()==Pilot->Ship);
    });
    Capture(TEXT("LaunchOpen"),{1350.,1930.,380.},{-70.,0.,-15.});
    Capture(TEXT("LaunchStair"),{651.,1010.,54.},{85.,145.,-39.});
    Walk(EKeys::W,TEXT("Board through open hatch"),[=]{return Pilot->InCabin() && Local().Y<33.;});
    After(.15f,[this,Pilot]{
        TestFalse(TEXT("Cannot change ships while aboard"),Pilot->CanChangeVessel());
        if(Pilot->bCheckpointEnabled)TestTrue(TEXT("Save walking inside the launch"),Pilot->WriteCheckpoint());
    });
    Capture(TEXT("LaunchInterior"),{29.,0.,127.},{400.,0.,102.});
    Walk(EKeys::D,TEXT("Approach seat"),[=]{return Pilot->InCabin() && Pilot->Cabin().AtSeat(Local());},2.5);
    Tap(EKeys::F);
    After(.2f,[this,Pilot]{
        TestTrue(TEXT("Pilot took seat"),Pilot->IsFlying());
        TestTrue(TEXT("Camera mounted at launch eye"),Pilot->Camera->GetRelativeLocation().Equals(SurveyVessel::Launch.Seat,.05));
    });
    Tap(EKeys::H);
    After(2.5f,[this,Pilot]{TestTrue(TEXT("Hatch and steps stowed"),Pilot->AccessPose<=.001f);});
    Capture(TEXT("LaunchCockpit"));
    Walk(EKeys::SpaceBar,TEXT("Take off and retract gear"),[=]{return Pilot->IsFlying() && Pilot->GearStow>.99;},8.);
    Walk(EKeys::LeftControl,TEXT("Return to landing pad"),[=]{return Pilot->IsShipLanded();},10.);
    After(.2f,[this,Pilot]{
        TestTrue(TEXT("Gear deployed"),Pilot->GearStow<.01);
        if(Pilot->IsFlying() && Pilot->OrbitalStation)Pilot->LatchPort(0);
    });
    After(3.5f,[this,Pilot]{
        TestTrue(TEXT("Transfer bridge at launch hatch"),Pilot->ClampedPort==0 && Pilot->OrbitalStation->BridgeWalkable(0));
    });
    Capture(TEXT("LaunchBerth"),{87.5,584.,126.},{87.5,100.,86.});
    Tap(EKeys::X);
    Walk(EKeys::S,TEXT("Return to hatch"),[=]{return Pilot->InCabin() && Local().X<95.;},2.);
    Walk(EKeys::D,TEXT("Walk across station bridge"),[=]{return !Pilot->InCabin() && Local().Y>475.;},4.);
    Walk(EKeys::A,TEXT("Re-enter launch from station"),[=]{return Pilot->InCabin() && Local().Y<66.;},4.);
    After(.2f,[this,Pilot]{
        Pilot->ResetDeveloperPosition();
        TestTrue(TEXT("Return to original vessel"),Pilot->ChangeVessel() && !Pilot->IsSurveyLaunch());
        if(Pilot->bCheckpointEnabled)
        {
            TestTrue(TEXT("Reload the launch checkpoint"),Pilot->ContinueCheckpoint());
            TestTrue(TEXT("Stored ship, cabin and hatch restored"),Pilot->IsSurveyLaunch() && Pilot->InCabin() && Pilot->bHatchOpen);
        }
        Pilot->ResetDeveloperPosition();
        if(Pilot->IsSurveyLaunch())Pilot->ChangeVessel();
        Pilot->ResetDeveloperPosition();
    });
    After(.1f,[=]{if(View)View->Destroy();});
    return true;
}
