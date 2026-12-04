#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyTerrain.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVesselMotion,"StarProject.Flight.CockpitMotion",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FVesselMotion::RunTest(const FString&)
{
    UWorld* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    APlayerController* PC=World?World->GetFirstPlayerController():nullptr;
    ASurveyPawn* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Pilot"),Pilot)) return false;
    AActor* Ship=nullptr;
    for(TActorIterator<AActor> It(World);It;++It)
        if(FindObjectFast<UProceduralMeshComponent>(*It,TEXT("SurveyVesselHull"))) {Ship=*It;break;}
    if(!TestNotNull(TEXT("Vessel"),Ship)) return false;
    auto* Glass=FindObjectFast<UWidgetComponent>(Ship,TEXT("CockpitHologram"));
    if(!TestNotNull(TEXT("Holographic sight"),Glass)) return false;
    auto Key=[PC](FKey K,bool Down){PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));};
    auto After=[](float Sec,TFunction<void()> F){ FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(F),Sec)); };
    Pilot->ResetDeveloperPosition(); FSurveyFlightFixture::AtSeat(Pilot);
    Key(EKeys::F,true);
    After(.2f,[=]{
        Key(EKeys::F,false);
        const FVector Up=FVector(.91,.28,-.3).GetSafeNormal();
        if(FParse::Param(FCommandLine::Get(),TEXT("LowAltitudeMotion")))
        {
            const FQuat Tangent=FRotationMatrix::MakeFromZX(Up,FVector::CrossProduct(Up,FVector::UpVector)).ToQuat();
            Ship->SetActorRotation(Tangent);
            Pilot->SetActorLocation(Up*(SurveyTerrain::GroundRadius(Up)+200000.));
        }
        else Pilot->SetActorLocation(Up*174.e6);
    });
    FString Dir;
    FParse::Value(FCommandLine::Get(),TEXT("MotionFrames="),Dir);
    if(FParse::Param(FCommandLine::Get(),TEXT("RecordMotion"))) Dir=FPaths::ProjectSavedDir()/TEXT("AirframeEvidence/Motion");
    if(!Dir.IsEmpty()) IFileManager::Get().MakeDirectory(*Dir,true);
    auto Handle=MakeShared<FDelegateHandle>();
    auto Count=MakeShared<int32>(0);
    if(!Dir.IsEmpty()) *Handle=UGameViewportClient::OnScreenshotCaptured().AddLambda(
        [=](int W,int H,const TArray<FColor>& Pixels){
            FImageUtils::SaveImageByExtension(*(Dir/FString::Printf(TEXT("%03d.jpg"),(*Count)++)),FImageView(Pixels.GetData(),W,H),98);
        });
    After(.25f,[=,this]{TestTrue(TEXT("Seated for motion run"),Pilot->IsFlying());});
    auto RestFov=MakeShared<float>(0.f);
    auto RestCorner=MakeShared<FVector2D>();
    const TCHAR* Legs[]={TEXT("stationary"),TEXT("precision lift"),TEXT("strafe"),TEXT("straight"),
        TEXT("straight cruise"),TEXT("cruise turn"),TEXT("turn after releasing Shift")};
    for(int Leg=0;Leg<UE_ARRAY_COUNT(Legs);++Leg)
    {
        if(Leg==5)
        {
            // The short frames above catch the boost ramp. Keep W+Shift held long enough
            // to exercise the same turn at terminal cruise as well.
            After(5.8f,[]{});
        }
        auto Error=MakeShared<double>(0.);
        auto SightError=MakeShared<double>(0.);
        auto RotationError=MakeShared<double>(0.);
        auto Start=MakeShared<FVector>();
        auto MaxCorner=MakeShared<double>(0.);
        auto MaxFov=MakeShared<double>(0.);
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([=,Frames=0]() mutable {
            if(Frames==0){
                *Start=Ship->GetActorLocation();
                if(Leg==0) *RestFov=PC->PlayerCameraManager->GetFOVAngle();
                if(Leg==3 || Leg==5){Key(EKeys::K,true);Key(EKeys::H,true);}

                Key(EKeys::SpaceBar,Leg==1);Key(EKeys::LeftAlt,Leg==1);Key(EKeys::D,Leg==2);
                Key(EKeys::W,Leg>=3);Key(EKeys::LeftShift,Leg==4 || Leg==5);
            }
            if(Frames==1 && (Leg==3 || Leg==5)){Key(EKeys::K,false);Key(EKeys::H,false);}
            if(Leg>=5) PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,World->GetDeltaSeconds()*600.,1));
            const APlayerCameraManager* Camera=PC->PlayerCameraManager;
            const FVector Eye=Ship->GetActorTransform().InverseTransformPosition(Camera->GetCameraLocation());
            *Error=FMath::Max(*Error,FVector::Distance(Eye,SurveyVessel::SeatEye));
            *RotationError=FMath::Max(*RotationError,FMath::RadiansToDegrees(Ship->GetActorQuat().AngularDistance(Camera->GetCameraRotation().Quaternion())));
            int32 W,H;
            PC->GetViewportSize(W,H);
            FVector2D Pixel;
            const bool Visible=PC->ProjectWorldLocationToScreen(Glass->GetComponentLocation(),Pixel);
            *SightError=FMath::Max(*SightError,Visible?FVector2D::Distance(Pixel,FVector2D(W*.5,H*.5)):double(W));
            FVector2D Corner;
            const FVector UpperRight=Glass->GetComponentTransform().TransformPosition(FVector(0,-432,220));
            if(PC->ProjectWorldLocationToScreen(UpperRight,Corner)){
                if(Leg==0 && Frames==0) *RestCorner=Corner;
                *MaxCorner=FMath::Max(*MaxCorner,FVector2D::Distance(*RestCorner,Corner));
            }else *MaxCorner=W;
            *MaxFov=FMath::Max(*MaxFov,double(FMath::Abs(Camera->GetFOVAngle()-*RestFov)));
            if(!Dir.IsEmpty()) FScreenshotRequest::RequestScreenshot(false);
            return ++Frames>=36;
        }));
        After(.03f,[=,this]{
            const double Travel=FVector::Dist(*Start,Ship->GetActorLocation());
            AddInfo(FString::Printf(TEXT("%s travel %.2f cm, max eye-to-seat %.5f cm, view rotation %.5f deg, sight offset %.3f px"),
                Legs[Leg],Travel,*Error,*RotationError,*SightError));
            TestTrue(TEXT("Camera samples this frame's seat"),*Error<.05);
            AddInfo(FString::Printf(TEXT("HUD outer corner %.4f px, horizontal FOV variation %.5f degrees"),*MaxCorner,*MaxFov));
            TestTrue(TEXT("Cruise preserves HUD scale and field of view"),*MaxCorner<.1 && *MaxFov<.001);
            TestTrue(TEXT("View rotates with hull"),*RotationError<.005);
            TestTrue(TEXT("Holographic sight stays centred"),*SightError<.1);
            TestTrue(TEXT("Flight input advances hull"),Leg==0?Travel<.01:Travel>1.);
        });
    }
    After(.1f,[=]{
        for(FKey K:{EKeys::LeftShift,EKeys::W,EKeys::D,EKeys::SpaceBar,EKeys::LeftAlt}) Key(K,false);
        if(Handle->IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(*Handle);
        Pilot->ResetDeveloperPosition();
    });
    return true;
}
#endif
