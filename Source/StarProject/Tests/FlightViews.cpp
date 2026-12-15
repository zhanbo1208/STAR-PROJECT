#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlightViewsTest,"StarProject.Flight.ViewControls",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFlightViewsTest::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestTrue(TEXT("Both flight rigs"),P && P->Ship && P->ParkedShip))return false;
    if(P->IsSurveyLaunch())P->AssembleVessel(false);
    P->ResetDeveloperPosition();
    auto Key=[=](FKey K,bool Down){
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
    };
    auto After=[](float Delay,TFunction<void()> Action){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action),Delay));
    };
    auto Tap=[=](FKey K){
        After(.055f,[=]{Key(K,true);});
        After(.07f,[=]{Key(K,false);});
    };
    auto Drag=[=](double X,double Y){
        After(.05f,[=]{
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,X,1));
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY,IE_Axis,Y,1));
        });
    };
    FString Folder;
    FParse::Value(FCommandLine::Get(),TEXT("ViewEvidence="),Folder);
    if(!Folder.IsEmpty())IFileManager::Get().MakeDirectory(*Folder,true);
    auto Shot=[=](FString Name){
        if(Folder.IsEmpty())return;
        After(.52f,[=]{FScreenshotRequest::RequestScreenshot(Folder/(Name+TEXT(".png")),false,false);});
        After(.1f,[]{});
    };
    for(bool Second:{false,true})
    {
        const FString Label=Second?TEXT("Launch"):TEXT("Original");
        const auto Heading=MakeShared<FQuat>(FQuat::Identity);
        After(.1f,[=,this]{
            P->ResetDeveloperPosition();
            if(Second)
            {
                const FTransform Other=P->ParkedShip->GetActorTransform();
                P->TeleportDeveloper(Other.TransformPosition({87.5,490.,-45.}),-Other.GetUnitAxis(EAxis::Y));
                P->FocusNearbyVessel();
            }
            TestEqual(Label+TEXT(" at correct ship"),P->IsSurveyLaunch(),Second);
            P->EnterCabin(P->Cabin().Aisle);
        });
        Tap(EKeys::F);
        After(.06f,[=,this]{
            TestTrue(Label+TEXT(" starts at seat"),P->IsFlying() && !P->IsExternalView() &&
                P->Camera->GetRelativeLocation().Equals(P->Cabin().Seat,.1));
            const FVector High=P->ShipPosition()+P->Ship->GetActorUpVector()*37000.;
            P->Ship->SetActorLocation(High);
            P->SetActorLocation(High);
            P->RefreshSkidContact();
            *Heading=P->Ship->GetActorQuat();
        });
        Tap(EKeys::F4);
        After(.1f,[=,this]{
            TestTrue(Label+TEXT(" external chase"),P->IsExternalView() && P->Camera->GetRelativeLocation().X< -1800.);
        });
        Shot(Label+TEXT("-Chase"));
        Tap(EKeys::Z);
        Drag(545.,-63.);
        After(.15f,[=,this]{
            TestTrue(Label+TEXT(" orbit camera changes, ship does not"),P->IsFreeLook() && FMath::Abs(P->LookYaw)>15. &&
                FMath::Abs(P->Camera->GetRelativeLocation().Y)>550. &&
                P->Ship->GetActorQuat().AngularDistance(*Heading)<.0001 && P->MouseCue.IsNearlyZero());
        });
        Shot(Label+TEXT("-Orbit"));
        Tap(EKeys::F4);
        Drag(-325.,70.);
        After(.15f,[=,this]{
            TestTrue(Label+TEXT(" cockpit independent head turn"),P->IsFreeLook() && !P->IsExternalView() &&
                P->Camera->GetRelativeLocation().Equals(P->Cabin().Seat,.1) &&
                FMath::Abs(P->Camera->GetRelativeRotation().Yaw)>5. && P->Ship->GetActorQuat().AngularDistance(*Heading)<.0001);
        });
        Shot(Label+TEXT("-Head"));
        After(.05f,[=]{Key(EKeys::Right,true);Key(EKeys::Up,true);Key(EKeys::W,true);});
        After(.23f,[=,this]{
            Key(EKeys::Right,false);Key(EKeys::Up,false);Key(EKeys::W,false);
            const FVector Nose=Heading->UnrotateVector(P->Ship->GetActorForwardVector());
            TestTrue(Label+TEXT(" arrows steer while looking away"),Nose.Y>.02 && Nose.Z>.02);
            TestTrue(Label+TEXT(" keyboard thrust remains available"),P->HullVelocity.Dot(Heading->GetForwardVector())>100.);
        });
        Tap(EKeys::Z);
        After(.1f,[=,this]{
            TestTrue(Label+TEXT(" Z centres view"),!P->IsFreeLook() && P->Camera->GetRelativeRotation().IsNearlyZero(.01));
            *Heading=P->Ship->GetActorQuat();
        });
        Drag(-70.,0.);
        After(.2f,[=,this]{
            TestTrue(Label+TEXT(" mouse turns hull again"),P->Ship->GetActorQuat().AngularDistance(*Heading)>.01);
        });
        Tap(EKeys::F4);
        Tap(EKeys::Z);
        Tap(EKeys::X);
        After(.1f,[=,this]{
            TestTrue(Label+TEXT(" leave seat restores walking view"),P->InCabin() && !P->bFreeLook && !P->bExternalView &&
                P->Camera->GetAttachParent()==P->GetRootComponent() && P->Camera->GetRelativeLocation().IsNearlyZero(.1));
            P->ResetDeveloperPosition();
        });
    }
    After(.1f,[=]{if(P->IsSurveyLaunch())P->AssembleVessel(false);P->ResetDeveloperPosition();});
    return true;
}
#endif
