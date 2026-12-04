#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyTerrain.h"
#include "../SurveyWorld.h"
#include "../SurveyOrbitSystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyAtmosphereVisual, "StarProject.Atmosphere.SkyViews",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyAtmosphereVisual::RunTest(const FString&)
{
    UWorld* World=GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    if (!TestNotNull(TEXT("Game viewport world"),World)) return false;
    TActorIterator<ASurveyPlanet> Planet(World);
    TActorIterator<ASurveyStar> Star(World);
    if (!Planet || !Star) { AddError(TEXT("Missing survey system")); return false; }
    const auto* Sky=Planet->Atmosphere.Get();
    if (!TestNotNull(TEXT("Native atmosphere"),Sky)) return false;
    TestTrue(TEXT("Atmosphere shares planet centre"),Sky->TransformMode==ESkyAtmosphereTransformMode::PlanetCenterAtComponentTransform);
    TestTrue(TEXT("Gas column spans the terrain radius"),Sky->BottomRadius<1500.f && Sky->BottomRadius+Sky->AtmosphereHeight>1500.f);
    TestTrue(TEXT("Meridian molecular scale height in kilometres"),Sky->RayleighExponentialDistribution>20.f && Sky->RayleighExponentialDistribution<26.f);
    TestTrue(TEXT("Shorter waves scatter more strongly"),Sky->RayleighScattering.B>Sky->RayleighScattering.G && Sky->RayleighScattering.G>Sky->RayleighScattering.R);
    TestTrue(TEXT("Existing star illuminates the atmosphere"),Star->Sunlight->IsUsedAsAtmosphereSunLight());
    auto* PC=World->GetFirstPlayerController();
    if (!PC) return false;
    auto* Camera=World->SpawnActor<ACameraActor>();
    auto* Previous=PC->GetViewTarget();
    auto* Hud=PC->GetHUD();
    const bool bShowHud=Hud && Hud->bShowHUD;
    if (Hud) Hud->bShowHUD=false;
    PC->SetViewTarget(Camera);
    auto Delay=[](float Seconds,TFunction<void()> Action)
    {
        FAutomationTestFramework::Get().EnqueueLatentCommand(
            MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action),Seconds));
    };
    auto Frame=[&](const TCHAR* Name,FVector Eye,FVector Aim,FVector Up)
    {
        Delay(.1f,[=]{Camera->SetActorLocationAndRotation(Eye,FRotationMatrix::MakeFromXZ(Aim,Up).Rotator());});
        Delay(1.f,[=]{FScreenshotRequest::RequestScreenshot(FString(Name),false,false);});
    };
    const double R=SurveyTerrain::MeanRadius;
    const FVector Sun=Star->GetActorLocation().GetSafeNormal();
    const FVector SolarTangent=FVector::CrossProduct(FVector::ZAxisVector,Sun).GetSafeNormal();
    const FVector Orbit=(SolarTangent+.45*Sun).GetSafeNormal()*R*2.7;
    Frame(TEXT("MeridianAtmosphereOrbit.png"),Orbit,-Orbit,FVector::ZAxisVector);
    const FVector Limb=SolarTangent*(R+140.e5);
    Frame(TEXT("MeridianAtmosphereLimb.png"),Limb,Sun-.36*SolarTangent,SolarTangent);
    const FVector Approach=FVector(R+300000.,-500000.,-80000.);
    Frame(TEXT("MeridianAtmosphereApproach.png"),Approach,FVector(R,0.,0.)-Approach,FVector::XAxisVector);
    Delay(.1f,[=]{PC->SetViewTarget(Previous); if (Hud) Hud->bShowHUD=bShowHud; Camera->Destroy();});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStellarAppearance, "StarProject.Atmosphere.StellarAppearance",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FStellarAppearance::RunTest(const FString&)
{
#if WITH_EDITOR
    FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    UWorld* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    if(!PC)return false;
    TActorIterator<ASurveyOrbitSystem> Systems(World);
    TActorIterator<ASurveyStar> Stars(World);
    TActorIterator<ASurveyPlanet> Planets(World);
    if(!Systems||!Stars||!Planets){AddError(TEXT("Missing live stellar system"));return false;}
    auto* System=*Systems;
    auto* Star=*Stars;
    auto* Clouds=Planets->Clouds.Get();
    auto* Camera=World->SpawnActor<ACameraActor>();
    auto* Previous=PC->GetViewTarget();
    auto* HUD=PC->GetHUD();
    const bool ShowHUD=HUD&&HUD->bShowHUD;
    if(HUD)HUD->bShowHUD=false;
    PC->SetViewTarget(Camera);
    const double Clock=System->Seconds();
    const double Started=World->GetTimeSeconds();
    const FVector Site=FVector(1.,.34,.09).GetSafeNormal();
    // Choose an actual sunset at the outcrop using the chart's orbit.
    constexpr double SunsetElevation=5.6;
    const double Threshold=FMath::Sin(FMath::DegreesToRadians(SunsetElevation));
    const double Period=2.*UE_DOUBLE_PI/System->Orbits()[System->Meridian()].Rate;
    double Low=0.,High=Period/96.;
    while(High<Period && System->StarPosition(High).GetSafeNormal().Dot(Site)>Threshold){Low=High;High+=Period/96.;}
    for(int I=0;I<32;++I){
        const double Mid=(Low+High)*.5;
        if(System->StarPosition(Mid).GetSafeNormal().Dot(Site)>Threshold)Low=Mid;else High=Mid;
    }
    System->SetSeconds(High);
    const FVector Sun=System->StarPosition(High).GetSafeNormal();
    const FVector Tangent=FVector::VectorPlaneProject(Site,Sun).GetSafeNormal();
    FString Dir;FParse::Value(FCommandLine::Get(),TEXT("StellarEvidence="),Dir);
    if(!Dir.IsEmpty())IFileManager::Get().MakeDirectory(*(Dir/TEXT("Report")),true);
    auto After=[](float Delay,TFunction<void()> Action){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action),Delay));
    };
    auto Frame=[&](const TCHAR* Name,FVector Eye,FVector Forward,FVector Up,double HorizontalFov){
        const bool OpenOrbit=FCString::Strcmp(Name,TEXT("Orbit"))==0;
        const bool Sunset=FCString::Strcmp(Name,TEXT("Sunset"))==0;
        const bool Eclipse=FCString::Strcmp(Name,TEXT("Occultation"))==0;
        After(.12f,[=]{
            Camera->GetCameraComponent()->SetFieldOfView(HorizontalFov);
            Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
            Camera->GetCameraComponent()->bOverrideAspectRatioAxisConstraint=true;
            Camera->GetCameraComponent()->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
            Camera->SetActorLocationAndRotation(Eye,FRotationMatrix::MakeFromXZ(Forward,Up).Rotator());
        });
        After(1.5f,[=,this]{
            const FVector ToStar=System->StarPosition(System->Seconds())-Eye;
            const double Distance=ToStar.Size();
            const double Angle=FMath::RadiansToDegrees(2.*FMath::Asin(ASurveyOrbitSystem::StarRadiusKm*1.e5/Distance));
            TestTrue(FString(Name)+TEXT(" light follows the apparent disc"),FMath::Abs(Star->Sunlight->LightSourceAngle-Angle)<.001);
            if(OpenOrbit||Eclipse)TestTrue(FString(Name)+TEXT(" visible photosphere"),FMath::Abs(System->VisiblePhotosphere(Eye,ToStar)-(Eclipse?0.:1.))<.001);
            if(!Dir.IsEmpty())FScreenshotRequest::RequestScreenshot(Dir/(FString(Name)+TEXT(".png")),false,false);
        });
        if(!Dir.IsEmpty()&&(OpenOrbit||Sunset||Eclipse))After(.35f,[=,this]{
            FImage Image;
            if(!TestTrue(FString(Name)+TEXT(" game frame saved"),FImageUtils::LoadImage(*(Dir/(FString(Name)+TEXT(".png"))),Image)))return;
            FVector2D Pixel;
            const FVector Direction=(System->StarPosition(System->Seconds())-Eye).GetSafeNormal();
            if(!TestTrue(TEXT("Disc projects into the frame"),PC->ProjectWorldLocationToScreen(Eye+Direction*1.e6,Pixel)))return;
            const int X=FMath::RoundToInt(Pixel.X),Y=FMath::RoundToInt(Pixel.Y);
            if(!TestTrue(TEXT("Disc is on screen"),X>=0&&X<Image.SizeX&&Y>=0&&Y<Image.SizeY))return;
            const FColor Color=Image.GetOnePixelLinear(X,Y).ToFColorSRGB();
            if(Eclipse)TestTrue(TEXT("Rime covers the bright photosphere"),FMath::Max3(Color.R,Color.G,Color.B)<120);
            else TestTrue(FString(Name)+TEXT(" sunlit disc has a white core"),FMath::Min3(Color.R,Color.G,Color.B)>230);
        });
        if(!Dir.IsEmpty()&&FCString::Strcmp(Name,TEXT("CloudTops"))==0){
            const bool WasVisible=Clouds->IsVisible();
            const FString ClearPath=Dir/TEXT("Report/CloudTopsClear.png");
            After(.35f,[=]{Clouds->SetVisibility(false);});
            After(.65f,[=]{FScreenshotRequest::RequestScreenshot(ClearPath,false,false);});
            After(.35f,[=,this]{
                Clouds->SetVisibility(WasVisible);
                FImage Sky,Clear;
                if(!TestTrue(TEXT("Both cloud comparison frames saved"),FImageUtils::LoadImage(*(Dir/TEXT("CloudTops.png")),Sky)
                    &&FImageUtils::LoadImage(*ClearPath,Clear)&&Sky.SizeX==Clear.SizeX&&Sky.SizeY==Clear.SizeY))return;
                int Samples=0,LitCloud=0;
                for(int Y=Sky.SizeY*3/4;Y<Sky.SizeY*19/20;Y+=16){
                    for(int X=Sky.SizeX/8;X<Sky.SizeX*7/8;X+=16){
                        ++Samples;
                        if(Sky.GetOnePixelLinear(X,Y).GetLuminance()>Clear.GetOnePixelLinear(X,Y).GetLuminance()+.045f)++LitCloud;
                    }
                }
                TestTrue(TEXT("Illuminated upper cloud field is visible against clear terrain"),LitCloud>Samples/10);
            });
        }
    };
    int Width=0,Height=0;PC->GetViewportSize(Width,Height);
    const double Aspect=Height>0?double(Width)/Height:16./9.;
    auto MeridianView=[&](const TCHAR* Name,double HeightKm,double Elevation,FVector2D DiscOnScreen,double Roll,double Fov){
        const double A=FMath::DegreesToRadians(Elevation);
        const FVector Up=Tangent*FMath::Cos(A)+Sun*FMath::Sin(A);
        const FVector OutcropView=FVector::VectorPlaneProject(Sun,Up).GetSafeNormal();
        const FVector ObserverUp=HeightKm<.01?(Up*SurveyTerrain::MeanRadius-OutcropView*5500.).GetSafeNormal():Up;
        const FVector Eye=ObserverUp*(SurveyTerrain::GroundRadius(ObserverUp)+HeightKm*1.e5);
        const FVector ToStar=(System->StarPosition(High)-Eye).GetSafeNormal();
        const double HalfWidth=FMath::Tan(FMath::DegreesToRadians(Fov*.5));
        const FVector ScreenRay(1.,(2.*DiscOnScreen.X-1.)*HalfWidth,(1.-2.*DiscOnScreen.Y)*HalfWidth/Aspect);
        const FQuat View=FRotationMatrix::MakeFromXZ(ToStar,Up.RotateAngleAxis(Roll,ToStar)).ToQuat()*
            FQuat::FindBetweenNormals(ScreenRay.GetSafeNormal(),FVector::ForwardVector);
        Frame(Name,Eye,View.GetForwardVector(),View.GetUpVector(),Fov);
    };
    MeridianView(TEXT("Orbit"),420.,-26.,{.10,.16},-36.,34.);
    MeridianView(TEXT("CloudTops"),51.,-11.4,{.47,.53},0.,55.);
    MeridianView(TEXT("Sunset"),.003,SunsetElevation,{.91,.49},0.,40.);
    if(FParse::Param(FCommandLine::Get(),TEXT("StellarSurvey"))){
        MeridianView(TEXT("CloudDay"),12.,12.,{.47,.40},0.,72.);
        MeridianView(TEXT("HighLimb"),85.,-12.,{.38,.38},-4.,60.);
    }
    // At this distance Rime is beyond the previous visual proxy and still covers the entire disc.
    const int Rime=System->Find(TEXT("rime"));
    if(Rime!=INDEX_NONE){
        const FVector Center=System->Position(Rime,High);
        const FVector Forward=(System->StarPosition(High)-Center).GetSafeNormal();
        Frame(TEXT("Occultation"),Center-Forward*150000.e5,Forward,System->North(),12.);
    }
    After(.4f,[=]{System->SetSeconds(Clock+World->GetTimeSeconds()-Started);PC->SetViewTarget(Previous);
        if(HUD)HUD->bShowHUD=ShowHUD;Camera->Destroy();});
    return true;
}
#endif
