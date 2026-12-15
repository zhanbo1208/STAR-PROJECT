#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../MeridianHabitat.h"
#include "../GinkgoStreet.h"
#include "../StationCity.h"
#include "../MeridianCity.h"
#include "../MeridianDistricts.h"
#include "../SurveyOrbitalStation.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "DynamicRHI.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "ProceduralMeshComponent.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#include "UnrealClient.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_4.h>
#include <d3d12.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
struct FSurveyView { const TCHAR* Name; double Azimuth; FVector Eye,Target; };
const FSurveyView ResidenceViews[]={
    {TEXT("quarters"),0.,{93.4,7.2,1.72},{86.3,11.1,1.65}},
    {TEXT("mess"),183.,{-93.8,-4.8,1.72},{-87.5,.5,1.0}},
    {TEXT("concourse"),180.,{62.,-3.5,1.72},{-14.,1.,2.35}},
    {TEXT("open-deck"),42.,{5.,-9.,1.72},{-3.,38.,3.}},
    {TEXT("window-lounge"),-3.,{94.4,2.5,1.72},{100.,-1.2,2.05}},
    {TEXT("dense-berths"),0.,{92.,22.,1.72},{86.6,8.,1.45}},
    {TEXT("main-dining"),180.,{93.,17.5,1.72},{86.8,4.8,1.48}},
    {TEXT("oblique-windows"),3.,{94.8,3.2,1.75},{105.2,-33.,5.35}}
};
const FSurveyView CityViews[]={
    {TEXT("central-station"),-1000.,{424.4,44.2,91.775},{445.,51.,97.}},
    {TEXT("window-park"),1.2,{93.,-2.,1.75},{106.,17.,2.2}},
    {TEXT("night-market"),183.,{94.,-27.,1.75},{91.,9.,3.1}},
    {TEXT("assembly-yard"),184.5,{113.,-34.,1.85},{191.,5.,7.5}}
};
class FHabitatSurveyRun final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    ASurveyOrbitalStation& Station;
    APlayerController& PC;
    ACameraActor* Camera;
    AActor* Previous;
    bool HUD,Received=false;
    TArray<FSurveyView> Views;
    FDelegateHandle Hook;
    FString Dir,CSV=TEXT("view,frame,wall_ms,gpu_ms,draws,triangles,local_mib\n");
    int View=0,Frame=-90;
    int Samples=240,Warmup=90;
    double Last=0.;
#if PLATFORM_WINDOWS
    IDXGIAdapter3* Adapter=nullptr;
#endif
    void SetView() {
        const auto& V=Views[View];
        // The two platform photo calls require the same vehicle berthed at opposite ends.
        if(FCString::Strcmp(V.Name,TEXT("Aisle"))==0 || FCString::Strcmp(V.Name,TEXT("A"))==0 || FCString::Strcmp(V.Name,TEXT("B"))==0 ||
           FCString::Strcmp(V.Name,TEXT("Train"))==0)
            Station.City->RestoreTrain(MeridianCity::StopId(V.Name[0]=='B'?2:1));
        const auto Aim=FRotationMatrix::MakeFromXZ(V.Target-V.Eye,FVector::ZAxisVector).ToQuat();
        const bool Fixed=V.Azimuth < -900.;
        Camera->AttachToComponent(Station.ResidenceParent(Fixed?0:1),FAttachmentTransformRules::KeepRelativeTransform);
        Camera->GetRootComponent()->SetRelativeTransform(FTransform(Aim,V.Eye*100.)*(Fixed?FTransform::Identity:MeridianHabitat::DeckFrame(0.,V.Azimuth)));
        Test.AddInfo(FString::Printf(TEXT("%s angle %.2f eye %s target %s; metres, deck-local"),V.Name,V.Azimuth,*V.Eye.ToString(),*V.Target.ToString()));
    }
    void Save(int32 W,int32 H,const TArray<FColor>& Pixels) {
        Received=FImageUtils::SaveImageByExtension(*(Dir/(FString(Views[View].Name)+TEXT(".jpg"))),FImageView(Pixels.GetData(),W,H),96);
    }
public:
    FHabitatSurveyRun(FAutomationTestBase& T,ASurveyOrbitalStation& S,APlayerController& P,TConstArrayView<FSurveyView> InViews,bool Art=false,double AimPhase=.70)
        :Test(T),Station(S),PC(P),Previous(P.GetViewTarget()),HUD(P.GetHUD()->bShowHUD),Views(InViews) {
        if(Art){Samples=12;Warmup=21;Frame=-Warmup;}
        Dir=FPaths::ProjectSavedDir()/TEXT("HabitatSurvey");
        FParse::Value(FCommandLine::Get(),TEXT("HabitatOutput="),Dir); IFileManager::Get().MakeDirectory(*Dir,true);
        Camera=S.GetWorld()->SpawnActor<ACameraActor>();Camera->AttachToComponent(S.RotorMesh(),FAttachmentTransformRules::KeepRelativeTransform);
        Camera->GetCameraComponent()->SetFieldOfView(81.f);Camera->GetCameraComponent()->bConstrainAspectRatio=false;
        // Match the exterior and the lighting direction across different builds and resolutions.
        S.Tick(float(FMath::Fmod(S.SpinRadians()+2.*UE_DOUBLE_PI+AimPhase,2.*UE_DOUBLE_PI)/MeridianHabitat::Rate()));
        SetView(); PC.SetViewTarget(Camera);PC.GetHUD()->bShowHUD=false;
        Hook=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FHabitatSurveyRun::Save);
#if PLATFORM_WINDOWS
        if(FString(GDynamicRHI->GetName())==TEXT("D3D12")) {
            auto* Device=static_cast<ID3D12Device*>(GDynamicRHI->RHIGetNativeDevice());
            IDXGIFactory4* Factory=nullptr;
            if(Device && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&Factory)))) {
                Factory->EnumAdapterByLuid(Device->GetAdapterLuid(),IID_PPV_ARGS(&Adapter));Factory->Release();
            }
        }
#endif
        Test.AddInfo(FString::Printf(TEXT("Viewport %s, %s, FOV 81"),*GEngine->GameViewport->Viewport->GetSizeXY().ToString(),*GRHIAdapterName));
        for(const TCHAR* Name:{TEXT("r.ScreenPercentage"),TEXT("r.AntiAliasingMethod"),TEXT("r.DynamicRes.OperationMode"),TEXT("r.VSync"),TEXT("t.MaxFPS"),TEXT("sg.ShadowQuality"),TEXT("sg.TextureQuality"),TEXT("sg.EffectsQuality"),TEXT("sg.PostProcessQuality")})
            Test.AddInfo(FString::Printf(TEXT("%s %.1f"),Name,IConsoleManager::Get().FindConsoleVariable(Name)->GetFloat()));
    }
    ~FHabitatSurveyRun() {
        UGameViewportClient::OnScreenshotCaptured().Remove(Hook);PC.SetViewTarget(Previous);PC.GetHUD()->bShowHUD=HUD;Camera->Destroy();
#if PLATFORM_WINDOWS
        if(Adapter) Adapter->Release();
#endif
    }
    bool Update() override {
        const double Now=FPlatformTime::Seconds();const double Ms=(Now-Last)*1000.;Last=Now;
        if(Frame>=0 && Frame<Samples) {
            double Memory=-1.;
#if PLATFORM_WINDOWS
            DXGI_QUERY_VIDEO_MEMORY_INFO Info{};
            if(Adapter && SUCCEEDED(Adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&Info))) Memory=Info.CurrentUsage/1048576.;
#endif
            CSV+=FString::Printf(TEXT("%s,%d,%.4f,%.4f,%d,%d,%.2f\n"),Views[View].Name,Frame,Ms,
                FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),GNumDrawCallsRHI[0],GNumPrimitivesDrawnRHI[0],Memory);
        }
        if(Frame==Samples) FScreenshotRequest::RequestScreenshot(false);
        if(Frame>Samples && (Received || Frame>Samples+60)) {
            Test.TestTrue(TEXT("Fixed view reached the viewport"),Received);
            if(++View==Views.Num()) {
                Test.TestTrue(TEXT("Saved frame timings"),FFileHelper::SaveStringToFile(CSV,*(Dir/TEXT("frames.csv"))));return true;
            }
            Frame=-Warmup-1;Received=false;SetView();
        }
        ++Frame;return false;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHabitatSurvey,"StarProject.Orbit.HabitatSurvey",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FHabitatSurvey::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    if(!S || !W->GetFirstPlayerController()) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHabitatSurveyRun>(*this,**S,*W->GetFirstPlayerController(),MakeArrayView(ResidenceViews)));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationCitySurvey,"StarProject.Orbit.StationCitySurvey",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationCitySurvey::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    if(!S || !W->GetFirstPlayerController())return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHabitatSurveyRun>(*this,**S,*W->GetFirstPlayerController(),MakeArrayView(CityViews)));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoLocalViews,"StarProject.Orbit.GinkgoLocalViews",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoLocalViews::RunTest(const FString&) {
    using namespace GinkgoStreet;
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    if(!S || !W->GetFirstPlayerController())return false;
    TArray<FSurveyView> Shots;
    const auto Below=FVector(-MeridianHabitat::WindowX,0.,Plinth-ServiceDrop);
    auto Shot=[&](const TCHAR* Name,FVector Pos,FVector Target) {
        Shots.Add({Name,Bearing,Below+Pos,Below+Target});
    };
    Shot(TEXT("Arrival"),{LocalRailX,CommonsY,1.936},{9.01,CommonsY,1.264});
    Shot(TEXT("Commons"),{15.281,-6.273,1.667},{10.375,-10.116,1.473});
    Shot(TEXT("Hub"),{14.762,CommonsY,1.681},{9.077,CommonsY,1.426});
    Shot(TEXT("Inlay"),{13.988,-8.936,2.858},{10.831,-9.621,.38});
    Shot(TEXT("Concourse"),{10.376,-12.006,1.642},{15.41,-8.718,1.578});
    Shot(TEXT("Seats"),{11.71,-7.187,1.642},{8.763,-4.417,1.534});
    Shot(TEXT("Railcar"),{12.783,-16.272,1.675},{17.581,-9.473,1.414});
    Shot(TEXT("Interior"),{17.501,-12.89,1.923},{17.485,-2.369,1.51});
    Shot(TEXT("Threshold"),{14.374,CommonsY,1.676},{17.442,CommonsY,1.343});
    Shot(TEXT("Platform"),{13.061,18.641,1.681},{13.147,-4.,1.47});
    Shot(TEXT("Crossing"),{12.229,-18.501,1.741},{20.791,-17.735,1.539});
    Shot(TEXT("Corner"),{19.877,-16.041,1.701},{20.806,-22.184,1.62});
    Shot(TEXT("Ascent"),{21.031,-25.151,1.984},{16.923,-25.2,4.81});
    Shot(TEXT("Exit"),{11.142,-25.17,5.91},{16.674,-25.247,5.231});
    Shot(TEXT("Return"),{14.104,-25.204,5.887},{10.278,-24.606,5.614});
    Shot(TEXT("FirstBridge"),{7.21,-22.273,6.028},{8.386,0.,8.23});
    Shots.Add({TEXT("Crossline"),MeridianCity::RailAzimuth,{111.986,0.,1.755},{100.4,0.,1.889}});
    Shots.Add({TEXT("Gate"),MeridianCity::RailAzimuth,{96.94,2.136,1.818},{102.241,-.119,1.923}});
    Shots.Add({TEXT("Landing"),MeridianCity::RailAzimuth,{101.239,3.786,2.628},{102.433,.644,.582}});
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHabitatSurveyRun>(*this,**S,*W->GetFirstPlayerController(),Shots,true,2.34));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoLineViews,"StarProject.Orbit.GinkgoLineViews",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoLineViews::RunTest(const FString&) {
    using namespace GinkgoStreet;
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    if(!S || !W->GetFirstPlayerController())return false;
    TArray<FSurveyView> Shots;
    const auto Base=FVector(-MeridianHabitat::WindowX,0.,Plinth-ServiceDrop);
    auto Shot=[&](const TCHAR* Name,int Stop,FVector Pos,FVector Target) {
        Shots.Add({Name,Angle(Stop),Base+Pos,Base+Target});
    };
    Shot(TEXT("West"),0,{10.118,-14.29,1.72},{16.7,-6.67,1.314});
    Shot(TEXT("Door"),0,{17.49,CommonsY,1.936},{9.01,CommonsY,1.264});
    Shot(TEXT("Salon"),0,{17.49,-12.205,1.721},{17.36,-1.773,1.388});
    Shot(TEXT("Screen"),0,{13.382,21.883,1.697},{15.584,10.096,1.546});
    Shot(TEXT("Transit"),1,{14.87,-13.65,1.731},{8.72,-8.929,1.672});
    Shot(TEXT("Route"),1,{10.031,10.34,1.72},{15.5,1.232,1.645});
    Shot(TEXT("Portal"),1,{13.071,-22.89,1.726},{7.,-25.23,3.296});
    Shot(TEXT("Upper"),1,{2.536,-25.162,5.962},{11.378,-25.149,4.376});
    Shot(TEXT("Orchard"),2,{14.627,12.503,1.677},{8.515,8.331,1.578});
    Shot(TEXT("Plaza"),2,{15.79,-14.717,6.118},{7.241,-24.58,6.436});
    Shot(TEXT("Tidal"),3,{13.093,-1.984,1.823},{10.91,-9.722,1.604});
    Shot(TEXT("Terminus"),4,{14.16,-17.698,1.681},{10.238,-9.392,1.716});
    Shot(TEXT("Stillwater"),4,{10.451,-13.282,5.93},{7.642,-23.12,6.378});
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHabitatSurveyRun>(*this,**S,*W->GetFirstPlayerController(),Shots,true,2.34));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTideportViews,"StarProject.Orbit.TideportViews",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FTideportViews::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();
    TActorIterator<ASurveyOrbitalStation> S(W);
    if(!S || !W->GetFirstPlayerController())return false;
    TArray<FSurveyView> Shots;
    const auto West=[&](const TCHAR* Name,int Stop,FVector Eye,FVector Aim) {
        const FVector Origin(-MeridianHabitat::WindowX,0.,GinkgoStreet::Plinth);
        Shots.Add({Name,GinkgoStreet::Angle(Stop),Origin+Eye,Origin+Aim});
    };
    const bool Gardens=FParse::Param(FCommandLine::Get(),TEXT("Botanical"));
    const bool Upper=FParse::Param(FCommandLine::Get(),TEXT("UpperViews"));
    if(Upper) {
        West(TEXT("TeaSteps"),2,{15.387,-20.221,1.675},{15.584,-10.529,4.011});
        West(TEXT("TeaEntry"),2,{16.178,-21.583,1.463},{16.302,-12.763,3.149});
        West(TEXT("TeaRise"),2,{15.81,-15.446,3.116},{16.097,-6.07,6.434});
        West(TEXT("TeaHall"),2,{7.822,-16.97,1.75},{14.088,-10.501,3.394});
        West(TEXT("TeaRoom"),2,{17.883,-3.673,7.56},{18.632,-11.619,7.264});
        West(TEXT("TeaBar"),2,{17.895,-7.39,7.61},{20.021,-10.607,7.42});
        West(TEXT("TeaTray"),2,{18.124,-14.194,7.396},{19.6,-13.5,6.879});
        West(TEXT("TeaReturn"),2,{18.439,-18.393,7.67},{11.25,-17.798,7.416});
        West(TEXT("TeaLookout"),2,{6.995,-17.639,7.677},{12.61,-10.363,3.49});
        West(TEXT("TeaLanding"),2,{17.972,-4.175,7.661},{15.677,-7.762,6.418});
        const auto Sky=[&](const TCHAR* Name,FVector Eye,FVector Aim) {
            const FVector Centre(MeridianCity::RailX,0.,0.);
            Shots.Add({Name,MeridianCity::RailAzimuth,Centre+Eye,Centre+Aim});
        };
        Sky(TEXT("SkySteps"),{-5.082,2.326,1.516},{-5.704,10.31,2.929});
        Sky(TEXT("SkyEntry"),{-5.364,3.63,1.75},{-5.316,12.545,4.956});
        Sky(TEXT("SkyHall"),{-5.416,22.897,1.73},{-6.33,10.11,4.14});
        Sky(TEXT("SkyRise"),{-3.623,10.334,4.367},{-6.74,15.921,6.837});
        Sky(TEXT("SkyBridge"),{-3.724,16.797,7.042},{-8.572,14.224,6.94});
        Sky(TEXT("SkyCross"),{-8.54,16.947,7.071},{-8.46,11.895,6.967});
        Sky(TEXT("SkyLab"),{-8.529,15.109,6.752},{-8.359,9.889,6.578});
        Sky(TEXT("SkyRoom"),{-8.561,11.866,6.929},{-8.5,17.748,6.908});
        Sky(TEXT("SkyDesk"),{-8.924,14.187,6.797},{-6.95,13.281,6.509});
        Sky(TEXT("SkyBloom"),{-8.549,18.308,6.983},{-8.542,21.773,6.88});
        Sky(TEXT("SkyNursery"),{-8.512,7.543,6.963},{-8.287,4.941,6.848});
        Sky(TEXT("SkyDome"),{-8.851,12.237,6.946},{-8.577,13.589,8.913});
    }
    if(!Upper && !FParse::Param(FCommandLine::Get(),TEXT("PortOnly"))) {
        West(TEXT("L02"),1,{12.17,-19.14,1.76},{9.73,-8.22,6.04});
        West(TEXT("Transit"),1,{10.93,-20.88,1.76},{9.86,-9.39,5.38});
        West(TEXT("Gallery"),1,{15.87,-17.52,5.89},{6.,-9.24,5.04});
        West(TEXT("L03"),2,{7.67,-19.46,1.75},{10.14,-8.89,2.62});
        West(TEXT("Harvest"),2,{7.56,-13.61,1.75},{11.43,-9.57,1.63});
        if(Gardens) {
            West(TEXT("Groves"),2,{6.11,-3.543,1.72},{8.45,-12.17,2.84});
            West(TEXT("Hallway"),2,{11.46,-12.91,-2.45},{9.92,-2.37,-2.536});
            West(TEXT("Canopy"),2,{6.19,-17.93,1.69},{8.28,-8.44,3.16});
            West(TEXT("Citrus"),2,{5.84,-11.21,1.61},{3.61,-8.42,1.93});
            West(TEXT("Balcony"),2,{6.28,-6.77,1.72},{15.46,-11.34,4.38});
            West(TEXT("Press"),2,{8.36,-11.96,1.72},{9.81,-10.26,1.31});
            West(TEXT("Link"),0,{32.91,-18.39,-2.45},{48.97,-18.39,-2.47});
        }
        West(TEXT("L04"),3,{4.25,-18.74,1.75},{10.16,-9.43,2.86});
        West(TEXT("Weir"),3,{15.16,-14.36,1.76},{10.95,-9.65,1.16});
        West(TEXT("L05"),4,{17.22,-12.35,1.75},{9.83,-9.56,1.81});
        West(TEXT("Library"),4,{7.69,-17.84,1.75},{14.74,-9.86,1.44});
    }
    if(!Upper && !FParse::Param(FCommandLine::Get(),TEXT("WestOnly"))) {
        if(Gardens)Shots.Append({
            {TEXT("Aisle"),1.75,{110.29,22.92,1.72},{109.75,9.41,3.63}},
            {TEXT("Petals"),1.75,{109.39,8.94,1.63},{106.26,6.21,1.91}},
            {TEXT("Winter"),1.75,{110.98,17.91,1.76},{106.22,11.38,4.96}},
            {TEXT("Pergola"),1.2,{92.62,-12.46,1.75},{93.76,4.82,2.64}},
            {TEXT("Workshop"),183.,{94.21,9.88,1.75},{91.61,17.79,2.34}},
            {TEXT("Hull"),184.5,{179.39,7.49,1.75},{192.13,-.314,7.61}},
            {TEXT("Plate"),184.5,{179.19,13.484,1.75},{196.76,-18.42,15.69}},
            {TEXT("Gantry"),184.5,{179.066,14.74,1.739},{198.47,-12.19,10.46}},
            {TEXT("Cradle"),184.5,{114.576,-34.61,1.741},{202.33,-8.49,10.26}}
        });
        Shots.Append({
            {TEXT("A"),1.75,{111.43,14.43,1.75},{111.98,4.22,3.43}},
            {TEXT("B"),181.75,{111.76,12.72,1.75},{111.64,4.95,3.07}},
            {TEXT("Conservatory"),1.75,{111.22,3.83,1.75},{107.78,14.87,4.39}},
            {TEXT("FoodCourt"),181.75,{111.68,3.27,1.75},{108.17,14.19,2.74}},
            {TEXT("Market"),183.,{95.01,6.15,1.75},{91.13,17.4,2.71}},
            {TEXT("Train"),1.75,{111.64,.65,1.75},{117.79,-.21,1.69}},
            {TEXT("Court"),0.,{74.46,-4.75,1.75},{63.54,4.03,6.13}},
            {TEXT("Yard"),184.5,{112.02,-24.15,1.75},{200.,-18.,10.13}},
            {TEXT("Keel"),184.5,{179.117,7.61,1.75},{201.,15.31,9.81}},
            {TEXT("Hub"),-1000.,{424.29,44.2,91.775},{453.,51.,96.55}},
            {TEXT("Dock"),-1000.,{410.27,141.67,91.775},{408.17,131.58,92.43}},
            {TEXT("Shuttle"),-1000.,{409.28,142.14,91.775},{403.04,132.77,92.46}}
        });
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FHabitatSurveyRun>(*this,**S,*W->GetFirstPlayerController(),Shots,true,2.34));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoViews,"StarProject.Orbit.GinkgoViews",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoViews::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    if(!S || !W->GetFirstPlayerController())return false;
    const auto Offset=FVector(-MeridianHabitat::WindowX,0,GinkgoStreet::Plinth);
    TArray<FSurveyView> Shots;
    auto Shot=[&](const TCHAR* Name,FVector Pos,FVector Target) {
        Shots.Add({Name,GinkgoStreet::Bearing,Offset+Pos,Offset+Target});
    };
    Shot(TEXT("Canal"),{6.89,-21.74,1.798},{8.26,-.2,4.23});
    Shot(TEXT("Promenade"),{3.01,-17.15,1.76},{8.9,3.,4.72});
    Shot(TEXT("Bridge"),{4.45,1.6,1.78},{12.95,-1.2,3.63});
    Shot(TEXT("Atrium"),{1.89,-7.17,8.38},{10.2,9.54,3.33});
    Shot(TEXT("Landing"),{21.43,-.05,5.19},{20.55,12.,4.96});
    Shot(TEXT("Home"),{17.47,-8.453,5.048},{13.,-8.52,4.82});
    Shot(TEXT("Evening"),{17.228,8.39,5.047},{13.,8.581,4.804});
    Shot(TEXT("Canopy"),{6.96,-25.54,1.85},{8.31,7.,5.38});
    Shot(TEXT("Berth"),{16.84,8.51,5.07},{14.36,11.212,4.81});
    Shot(TEXT("Galley"),{15.91,8.462,5.038},{16.565,5.62,4.921});
    Shot(TEXT("View"),{15.15,8.55,4.81},{7.,10.1,3.64});
    Shot(TEXT("Balcony"),{11.836,8.72,5.18},{5.,21.,2.92});
    Shot(TEXT("Sublevel"),{12.54,-20.716,-2.49},{15.75,4.98,-2.605});
    Shot(TEXT("Railcar"),{11.23,-17.71,-2.59},{17.21,-12.3,-2.64});
    Shot(TEXT("Mains"),{4.236,-18.73,-2.53},{5.29,8.,-2.44});
    Shot(TEXT("Arrival"),{13.97,-25.18,1.74},{19.68,-25.147,-1.39});
    Shot(TEXT("Kitchen"),{14.11,-17.18,1.69},{19.51,-17.70,1.59});
    Shot(TEXT("Reading"),{14.64,7.69,1.66},{18.778,9.48,1.489});
    Shot(TEXT("Window"),{15.232,-8.22,4.86},{7.,-16.6,3.47});
    Shot(TEXT("Stairs"),{10.67,.27,1.748},{17.34,0.,3.41});
    if(FParse::Param(FCommandLine::Get(),TEXT("GinkgoDetails"))) {
        Shot(TEXT("Rill"),{5.11,-13.72,1.63},{7.09,-9.41,.02});
        Shot(TEXT("Waterline"),{6.879,-19.48,.565},{6.86,-4.4,1.58});
        Shot(TEXT("Ferns"),{8.091,-14.113,1.449},{9.51,-12.68,.936});
        Shot(TEXT("Trunk"),{8.62,-19.515,1.26},{10.141,-17.35,2.43});
        Shot(TEXT("Branch"),{11.612,-7.508,5.11},{9.59,-5.601,5.41});
        Shot(TEXT("Supper"),{15.511,-8.318,4.913},{14.37,-8.76,4.366});
        Shot(TEXT("Folds"),{16.094,10.09,4.857},{14.492,11.428,4.264});
        Shot(TEXT("Counter"),{16.369,6.924,5.167},{16.084,5.57,4.645});
        Shot(TEXT("Room"),{17.358,7.703,4.951},{13.136,8.41,4.802});
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHabitatSurveyRun>(*this,**S,*W->GetFirstPlayerController(),Shots,true,2.34));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationArchitecture,"StarProject.Orbit.StationArchitecture",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationArchitecture::RunTest(const FString&) {
    using namespace MeridianDistricts;
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    if(!S || !W->GetFirstPlayerController())return false;
    TArray<FSurveyView> Shots={
        {TEXT("meridian"),-1000.,{-4650.,5520.,3300.},{220.,0.,0.}},
        {TEXT("bearing"),-1000.,{-1004.,665.,476.},{35.,247.,63.}},
        {TEXT("rim"),-1000.,{608.,1640.,-1310.},{0.,1340.,-1050.}},
        {TEXT("spine"),-1000.,{2650.,960.,-551.},{1740.,218.,-160.}},
        {TEXT("fork"),-1000.,{-2370.,583.,298.},{-1572.,127.,-42.}},
        {TEXT("services"),-1000.,{-1162.,-431.,-573.},{-92.,-172.,-86.}},
        {TEXT("courtyard"),183.,{93.6,-13.,1.77},{86.2,-7.12,2.42}},
        {TEXT("canteen"),183.,{89.54,16.11,1.83},{81.84,21.37,1.69}},
        {TEXT("court"),0.,{74.,-5.7,1.74},{62.,7.,2.15}},
        {TEXT("garden"),1.2,{101.,-5.,1.75},{96.5,6.,2.14}},
        {TEXT("kiln"),183.,{94.,-27.,1.75},{87.,-15.,2.21}},
        {TEXT("kitchen-row"),183.,{94.,8.,1.75},{88.,15.,1.92}},
        {TEXT("reading-hall"),1.75,{77.,-1.,1.75},{63.,7.7,2.27}},
        {TEXT("baggage"),181.75,{65.52,-1.39,1.75},{54.32,8.01,2.12}},
        {TEXT("crossline"),181.75,{85.,-1.74,1.74},{71.,1.7,2.94}},
        {TEXT("platform"),1.75,{102.4,.6,1.75},{114.4,0.,1.93}},
        ResidenceViews[0],ResidenceViews[1],ResidenceViews[2]
    };
    TSet<int> Seen;
    ForEachPlot([&](int Z,int Bay,int Half,int Band,const FLot& Lot,const FTransform& Pose){
        if(FMath::Abs(Bay)>=21 || !Half || Bay==0 || Seen.Contains(Lot.Use))return;
        Seen.Add(Lot.Use);
        const double Angle=(Z==1?0.:180.)+3.*Bay+.75;
        const auto Local=Pose.GetRelativeTransform(MeridianHabitat::DeckFrame(0,Angle));
        auto At=[&](FVector P){return Local.TransformPosition(P*100.)*.01;};
        const bool Window=Lot.Use>=Reading;
        FVector Where=Window?FVector(-5.,-10.,1.78):FVector(1.2,-10.8,1.78);
        double X=Lot.Use==Observatory?(Lot.Variant?-6.:6.):6.;
        if(Lot.Use==Archive || Lot.Use==Ward || Lot.Use==Assay || Lot.Use==Homes || Lot.Use==Kitchen)X=-7.;
        FVector Target=Window?FVector(-9.6,-14.,1.31):FVector(X,0.,Lot.Use==Observatory?4.4:2.7);
        if(!Window && Lot.Use!=Observatory && Lot.Use!=Grove) {
            Where={-3.09,-6.53,1.82};Target={-8.4,.82,2.14};
            if(Lot.Use==Workshop || Lot.Use==Assay){Where={-4.19,3.23,1.82};Target={-8.73,-.37,1.98};}
            if(Lot.Use==Depot || Lot.Use==Archive){Where={-3.28,7.18,1.76};Target={-8.87,1.46,2.14};}
        }
        Shots.Add({Buildings[Lot.Use].Asset,Angle,At(Where),At(Target)});
    });
    TestEqual(TEXT("All building programs sampled"),Seen.Num(),int(Count));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHabitatSurveyRun>(*this,**S,*W->GetFirstPlayerController(),MakeArrayView(Shots),true));return true;
}
#endif
