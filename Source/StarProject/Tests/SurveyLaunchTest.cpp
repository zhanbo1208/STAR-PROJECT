#include "../SurveyLaunch.h"
#include "../SurveyMode.h"
#include "../SurveyPort.h"
#include "../MeridianBerth.h"
#include "../SurveyOrbitalStation.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/BodySetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FParkedLaunchTest,"StarProject.Flight.ParkedLaunch",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FParkedLaunchTest::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestTrue(TEXT("Both ships present at Meridian"),P && P->Port && P->Ship && P->ParkedShip))return false;
    if(P->IsSurveyLaunch())P->AssembleVessel(false);
    P->ResetDeveloperPosition();
    auto* Original=P->Ship.Get();
    auto* Launch=Cast<ASurveyLaunch>(P->ParkedShip.Get());
    if(!TestNotNull(TEXT("Independent Survey Launch"),Launch))return false;
    const FTransform Hull=Launch->GetActorTransform();
    const FVector First=P->Port->PadPosition(0),Second=P->Port->PadPosition(1);
    TestTrue(TEXT("Original remains on stand 01"),P->CurrentHangar()==0 && P->IsShipLanded());
    TestTrue(TEXT("Launch on stand 02, clear of original"),P->ParkedHangar==1 &&
        FVector::Dist(Hull.GetLocation(),Second)<235. && FVector::Dist(Original->GetActorLocation(),Hull.GetLocation())>11000.);
    const FVector Up=Hull.GetUnitAxis(EAxis::Z);
    for(int I=0;I<4;++I)
    {
        const FVector Foot=Hull.TransformPosition(ASurveyLaunch::Foot(I));
        FHitResult Ground;
        TestTrue(*FString::Printf(TEXT("Foot %d within two centimetres of platform"),I),
            World->LineTraceSingleByChannel(Ground,Foot+Up*40.,Foot-Up*40.,ECC_GameTraceChannel1) &&
            FVector::Dist(Foot,Ground.ImpactPoint)<2.);
    }
    FHitResult Wall;
    TestTrue(TEXT("Standby hull blocks the walking channel"),
        World->LineTraceSingleByChannel(Wall,Hull.TransformPosition({0.,600.,0.}),
            Hull.TransformPosition({0.,-600.,0.}),ECC_GameTraceChannel2) && Wall.GetActor()==Launch);
    auto After=[](float Sec,TFunction<void()> Callback){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Callback),Sec));
    };
    FString Folder;
    if(FParse::Value(FCommandLine::Get(),TEXT("ParkedViews="),Folder))
    {
        IFileManager::Get().MakeDirectory(*Folder,true);
        auto* View=World->SpawnActor<ACameraActor>();
        auto* HUD=PC->GetHUD();
        const bool ShowHUD=HUD && HUD->bShowHUD;
        if(HUD)HUD->bShowHUD=false;
        View->GetCameraComponent()->SetFieldOfView(67.f);
        auto Photograph=[=](const TCHAR* Name,FVector Eye,FVector At){
            After(.1f,[=]{
                const FQuat Look=FRotationMatrix::MakeFromXZ(At-Eye,Hull.GetUnitAxis(EAxis::Z)).ToQuat();
                View->SetActorLocationAndRotation(Eye,Look);
                PC->SetViewTarget(View);
            });
            After(1.f,[=]{FScreenshotRequest::RequestScreenshot(Folder/Name,false,false);});
        };
        const FVector Mid=(First+Second)*.5+Hull.GetUnitAxis(EAxis::X)*750.;
        Photograph(TEXT("West-01-02.png"),Mid+Up*17900.+Hull.GetUnitAxis(EAxis::Y)*3000.,Mid);
        Photograph(TEXT("West-02.png"),Hull.TransformPosition({1900.,1950.,620.}),Hull.TransformPosition({-90.,0.,-30.}));
        After(.3f,[=]{if(HUD)HUD->bShowHUD=ShowHUD;PC->SetViewTarget(P);View->Destroy();});
    }
    const FVector OriginalRest=Original->GetActorLocation()+Original->GetActorForwardVector()*700.;
    const FVector Door=Hull.TransformPosition({SurveyVessel::Launch.DoorX,490.,-45.});
    After(.1f,[=,this]{
        Original->SetActorLocation(OriginalRest);
        P->TeleportDeveloper(Door,-Hull.GetUnitAxis(EAxis::Y));
        TestTrue(TEXT("On foot by the starboard hatch"),P->AtParkedDoor() && !P->NavigationPanel);
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Pressed,1.));
    });
    After(.15f,[=,this]{
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Released,0.));
        TestTrue(TEXT("F opens the same parked ship without relocating the pilot"),
            P->Ship==Launch && P->bHatchOpen && P->IsShipLanded() && FVector::Dist(P->GetActorLocation(),Door)<10.);
        TestTrue(TEXT("Previous ship stays at its actual off-centre landing"),P->ParkedShip==Original &&
            P->ParkedHangar==0 && Original->GetActorLocation().Equals(OriginalRest,1.));
        if(P->bCheckpointEnabled)TestTrue(TEXT("Save both ships"),P->WriteCheckpoint());
        const FTransform FirstHull=Original->GetActorTransform();
        P->TeleportDeveloper(FirstHull.TransformPosition({220.,-390.,-45.}),FirstHull.GetUnitAxis(EAxis::Y));
        P->FocusNearbyVessel();
        TestTrue(TEXT("Approach port hatch on foot without selecting a ship"),P->Ship==Original &&
            P->ParkedShip==Launch && P->CurrentHangar()==0 && P->bParkedHatchOpen);
        if(P->bCheckpointEnabled)TestTrue(TEXT("Restore both landing locations"),P->ContinueCheckpoint() &&
            P->Ship==Launch && P->ParkedShip==Original && Original->GetActorLocation().Equals(OriginalRest,1.)
            && P->CurrentHangar()==1 && P->bHatchOpen);
        if(P->IsSurveyLaunch())P->AssembleVessel(false);
        P->ResetDeveloperPosition();
    });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyLaunchTest,"StarProject.Flight.SurveyLaunch",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyLaunchTest::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Survey pilot"),Pilot)) return false;
    if(Pilot->IsSurveyLaunch())Pilot->AssembleVessel(false);
    Pilot->ResetDeveloperPosition();
    auto* Launch=Cast<ASurveyLaunch>(Pilot->ParkedShip.Get());
    if(!TestNotNull(TEXT("Survey Launch at second stand"),Launch))return false;
    const FTransform Landing=Launch->GetActorTransform();
    Pilot->TeleportDeveloper(Landing.TransformPosition({87.5,1320.,-45.}),-Landing.GetUnitAxis(EAxis::Y));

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
    auto Local=[Pilot,Launch]{return Launch->GetActorTransform().InverseTransformPosition(Pilot->GetActorLocation());};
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
        After(.6f,[=]{FScreenshotRequest::RequestScreenshot(FString(Name),false,false);});
        After(.15f,[=]{PC->SetViewTarget(Pilot);});
    };

    Walk(EKeys::W,TEXT("Walk to starboard stair"),[=]{return Local().Y<510.;});
    After(.1f,[this,Pilot]{
        TestTrue(TEXT("Hatch acquired on foot with no navigation menu"),Pilot->IsSurveyLaunch() && !Pilot->NavigationPanel);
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
        Pilot->FocusNearbyVessel();
        TestTrue(TEXT("Stay on the launch while aboard"),Pilot->IsSurveyLaunch());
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
        const FTransform Other=Pilot->ParkedShip->GetActorTransform();
        Pilot->TeleportDeveloper(Other.TransformPosition({220.,-390.,-45.}),Other.GetUnitAxis(EAxis::Y));
        Pilot->FocusNearbyVessel();
        TestFalse(TEXT("Return to original vessel at its own door"),Pilot->IsSurveyLaunch());
        if(Pilot->bCheckpointEnabled)
        {
            TestTrue(TEXT("Reload the launch checkpoint"),Pilot->ContinueCheckpoint());
            TestTrue(TEXT("Stored ship, cabin and hatch restored"),Pilot->IsSurveyLaunch() && Pilot->InCabin() && Pilot->bHatchOpen);
        }
        Pilot->ResetDeveloperPosition();
        if(Pilot->IsSurveyLaunch())Pilot->AssembleVessel(false);
        Pilot->ResetDeveloperPosition();
    });
    After(.1f,[=]{if(View)View->Destroy();});
    return true;
}
