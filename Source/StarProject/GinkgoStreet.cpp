#include "GinkgoStreet.h"
#include "StationCity.h"
#include "StationResidence.h"
#include "SurveyOrbitalStation.h"
#include "SurveyTerrain.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
using namespace GinkgoStreet;
constexpr int Plots[]={-3,-2,-1,1,2,3};
constexpr double Trees[]={-17.54,-5.94,5.86,18.10};
const TCHAR* const Shops[]={TEXT("Hall"),TEXT("Kitchen"),TEXT("Nursery"),TEXT("Library"),TEXT("Lounge"),TEXT("Clinic")};
const TCHAR* const Facades[]={TEXT("01    /    ARRIVALS"),TEXT("02    /    SHARED KITCHEN"),TEXT("03    /    WINTER GARDEN"),
                              TEXT("04    /    LIBRARY"),TEXT("05    /    TEA ROOM"),TEXT("06    /    CLINIC")};
}

void UStationCity::BuildGinkgo(USceneComponent* Wheel)
{
    using namespace GinkgoStreet;
    auto* Street=NewObject<USceneComponent>(Station);
    Street->SetupAttachment(Wheel);
    Street->SetRelativeTransform(Frame());Street->RegisterComponent();
    TMap<FString,UStaticMesh*> Models;
    auto Part=[&](const FString& Name,FVector M=FVector::ZeroVector,double Yaw=0.) {
        UStaticMesh*& Mesh=Models.FindOrAdd(Name);
        if(!Mesh)Mesh=LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/Survey/OrbitalStation/City/Ginkgo/SM_Ginkgo"))+Name));
        if(!ensureMsgf(Mesh,TEXT("Missing Ginkgo module %s"),*Name))return;
        auto* C=NewObject<UStaticMeshComponent>(Station);
        C->SetupAttachment(Street);C->SetMobility(EComponentMobility::Movable);
        C->SetLightingChannels(false,false,true);C->SetStaticMesh(Mesh);C->SetRelativeLocationAndRotation(M*100.,FRotator(0,Yaw,0));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCollisionResponseToAllChannels(ECR_Block);
        C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);
        C->SetCullDistance(34000.);C->ComponentTags.Add(TEXT("GinkgoStreet"));C->RegisterComponent();
        if(Name==TEXT("Canal")) {
            SetupPond(Canal,C);
        } else {
            StreetBodies.Add(C);
            if(Name!=TEXT("Platform") && Name!=TEXT("Coach") && Name!=TEXT("Commons") &&
               Name!=TEXT("Paving") && Name!=TEXT("Home"))
                Canal.Reflected.Add(C);
        }
    };
    auto Light=[&](FVector Pos,FVector Aim,float Flux,double Radius,FLinearColor Color,double W,double H,bool Window=false) {
        auto* L=NewObject<URectLightComponent>(Station);
        L->SetupAttachment(Street);L->SetMobility(EComponentMobility::Movable);
        L->SetRelativeLocationAndRotation(Pos*100.,Aim.Rotation());
        L->SetIntensityUnits(ELightUnits::Lumens);L->SetLightColor(Color);
        L->SetLightingChannels(false,false,true);
        L->SetIntensity(Flux*(Radius>16.f ? .27f:.089f));L->SetAttenuationRadius(Radius*100.f);
        L->SetSourceWidth(W*100.f);L->SetSourceHeight(H*100.f);
        L->SetCastShadows(Radius>16.f || Window);
        L->SetSpecularScale(Window?.24f:Radius>16.f?.297f:.215f);
        // Only neighbouring windows contribute to shadowing at walking height.
        // Let them fade before the next pair of homes comes into range.
        L->MaxDrawDistance=Window?1000.f:(Radius>16.f?5700.f:8700.f);
        L->MaxDistanceFadeRange=Window?281.f:1870.f;
        L->RegisterComponent();
    };
    const FLinearColor Day(1.f,.805f,.534f),Warm(1.f,.441f,.192f),Honey(1.f,.536f,.257f);
    Part(TEXT("Paving"));Part(TEXT("Walk"));Part(TEXT("Canal"));Part(TEXT("Stairs"));
    for(double End:{-29.4,29.4})Part(TEXT("Gate"),{6.9,End,0});
    Part(TEXT("Platform"),{0.,0.,-ServiceDrop});
    Part(TEXT("Commons"),{0.,0.,-ServiceDrop});
    for(double Y:{-25.2,-16.8,-8.4,0.,8.4,16.8,25.2}) {
        if(Y!=-8.4)Light({11.91,Y,-.98},{.0,.0,-1.},988,8.9,{.74f,.89f,1.f},5.94,.34);
        Light({4.25,Y,-.98},{.0,.0,-1.},879,7.8,Day,5.94,.34);
        if(Y>-20.)Light({14.53,Y,-1.07},{.84,.0,-.77},525,6.8,Day,3.11,.32);
    }
    Light({CommonsX,CommonsY,2.995-ServiceDrop},{.0,0.,-1.},1290,7.86,{1.f,.868f,.679f},2.72,2.38,true);
    Light({9.231,CommonsY,2.827-ServiceDrop},{-.45,0.,-1.},294,3.7,Day,2.99,.20);
    for(double D:{-4.62,4.62}){
        Light({9.18,CommonsY+D,2.734-ServiceDrop},{-.14,0,-1.},381,3.68,Honey,2.04,.26);
    }
    Light({18.63,CrossingY,-1.018},{.64,0.,-1.},850,6.95,Day,3.19,.36);
    Light({22.24,-21.683,-1.24},{-.31,0.,-1.},411,5.9,Warm,2.61,.31);
    Light({22.26,-25.2,-.93},{-.43,0.,-1.},651,7.,Day,1.34,.4);
    Light({16.379,-25.2,2.582},{.413,.0,-1.},582,7.93,Day,1.804,.47);
    for(int I=0;I<7;++I) {
        const double Y=(I-3)*Pitch;
        Part(TEXT("Rib"),{0,Y-.5*Pitch,0});
        // Oblique daylight passes the actual mullions and canopy.
        Light({.91,Y-1.92,7.835},{1.,.58,-.81},2490,19.8,{1.f,.799f,.572f},1.89,1.16);
        Light({6.78,Y,12.47},{.01,.0,-1},1302,15,{.642f,.772f,1.f},5.72,1.964);
        Light({12.07,Y-3.15,2.12},{-.57,.26,-.63},124,4.8,Warm,.29,.21);
        if(I==3){
            for(double Z:{3.94,7.49,9.91}) Light({17.42,.03,Z},{0,0,-1},508,6,Warm,2.,.45);
            continue;
        }
        const int Slot=I<3?I:I-1;
        Part(Shops[Slot],{Front,Y,0});
        for(double Side:{-1.,1.})Light({16.21,Y+Side*2.03,2.48},{0,0,-1},446,6.6,Warm,1.03,.61);
        for(int Level=1;Level<=2;++Level) {
            const FVector Base(Front,Y,Level*Rise);
            Part(TEXT("Home"),Base);Part((Level+I)%3?TEXT("Balcony"):TEXT("Laundry"),Base);
            Light(Base+FVector(-.53,-.62,2.18),{1.,.29,-.516},288,6.4,{.859f,.881f,1.f},2.61,1.42,true);
            Light(Base+FVector(2.321,-.12,2.775),{-.23,.0,-1.},207,5.32,Honey,1.83,.85);
            Light(Base+FVector(6.24,2.84,2.714),{0.,.0,-1.},115,3.4,Day,.42,.4);
            Light(Base+FVector(3.42,-2.438,1.804),{.06,-.34,-1.},285,2.62,Warm,3.21,.14);
            Light(Base+FVector(8.343,0.,2.895),{0,0,-1},258,5.72,Day,3.03,.25);
            auto* Lamp=NewObject<UPointLightComponent>(Station);
            Lamp->SetLightingChannels(false,false,true);Lamp->SetupAttachment(Street);Lamp->SetRelativeLocation((Base+FVector(1.17,2.53,1.50))*100.);
            Lamp->SetIntensityUnits(ELightUnits::Lumens);Lamp->SetIntensity(19.f);
            Lamp->SetAttenuationRadius(262.);Lamp->SetSourceRadius(8.);Lamp->SetLightColor(Warm);
            Lamp->MaxDrawDistance=4900.;Lamp->MaxDistanceFadeRange=900.;Lamp->SetCastShadows(false);Lamp->RegisterComponent();
            BedsideLights.Add(Key(Level,I-3,TEXT("LIGHT")),Lamp);
        }
    }
    // Final rib also frames the transition to A23.
    Part(TEXT("Rib"),{0,29.4,0},0.);
    for(double Y:Trees) {
        Part((Y<-10. || (Y>0. && Y<10.))?TEXT("Tree"):TEXT("Crown"),{10.031,Y,0});
        Light({8.03,Y-1.627,9.018},{.46,.17,-.73},315,8.9,Day,1.64f,.69f);
    }
    for(double Y:{-26.42,-12.37,-2.96,2.96,12.08,26.76})Part(TEXT("Flowers"),{9.405,Y,0});
    for(double Y:{-24.87,-16.80,-8.4,8.4,16.8,24.87}) {
        Part(TEXT("Bench"),{1.612,Y,0});
        Light({1.79,Y-3.8,2.04},{.83,0.,-.56},128,4.84,Honey,.25,.22);
    }
}

void UStationCity::SetupPond(FStationPond& Pond,UStaticMeshComponent* Mesh)
{
    Pond.Surface=Mesh->CreateDynamicMaterialInstance(0);
    // A mirrored view below the walk sees only above-water architecture.
    // No global clip-plane option or recursive water pass is necessary.
    Pond.View=NewObject<USceneCaptureComponent2D>(Station);
    Pond.View->SetupAttachment(Mesh->GetAttachParent());
    Pond.View->bCaptureEveryFrame=false;
    Pond.View->bCaptureOnMovement=false;
    Pond.View->CaptureSource=SCS_SceneColorHDR;
    Pond.View->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Pond.View->MaxViewDistanceOverride=7300.f;
    Pond.View->LODDistanceFactor=1.85f;
    Pond.View->ShowFlags.SetDynamicShadows(false);
    Pond.View->ShowFlags.SetTemporalAA(false);
    Pond.View->ShowFlags.SetAtmosphere(false);
    Pond.View->ShowFlags.SetCloud(false);
    Pond.View->ShowFlags.SetFog(false);
    Pond.View->ShowFlags.SetMotionBlur(false);
    Pond.View->RegisterComponent();
}

void UStationCity::UpdateWaterView(FStationPond& Pond,const FTransform& Street,FVector LocalEye)
{
    // Eye, rays and cache are in the rotating street frame, in centimetres.
    // Holding still therefore costs one capture even while the planet turns.
    const double SurfaceZ=Pond.Centre.Z;
    if(!Pond.Surface || !Pond.View || LocalEye.Z<=SurfaceZ || LocalEye.Z>1490. ||
       LocalEye.X<-400. || LocalEye.X>2140. || FMath::Abs(LocalEye.Y)>4050.)return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->PlayerCameraManager)return;
    const auto Look=Street.GetRotation().Inverse()*PC->PlayerCameraManager->GetCameraRotation().Quaternion();
    FVector Fwd=Look.GetAxisX(),Right=Look.GetAxisY();
    // Project the surface bounds onto the view axis before allocating a capture.
    const FVector ToSurface=Pond.Centre-LocalEye;
    if(Fwd.Dot(ToSurface)+Pond.HalfExtent.X*FMath::Abs(Fwd.X)+Pond.HalfExtent.Y*FMath::Abs(Fwd.Y)<=0.)return;
    if(&Pond!=&Canal) {
        const auto ToPlanet=-Street.GetLocation();
        const auto Radius=SurveyTerrain::MeanRadius;
        const auto Horizon=FMath::Sqrt(FMath::Max(1.,ToPlanet.SizeSquared()-Radius*Radius));
        const auto Axis=Street.InverseTransformVectorNoScale(ToPlanet/Horizon);
        Pond.Surface->SetVectorParameterValue(TEXT("MirrorPlanet"),FLinearColor(Axis.X,Axis.Y,Axis.Z,1.f));
    }
    Fwd.Z=-Fwd.Z;Right.Z=-Right.Z;
    const double Now=GetWorld()->GetTimeSeconds();
    const double Turn=Fwd.Dot(Pond.Forward);
    const double Moved=FVector::DistSquared(LocalEye,Pond.Eye);
    if(Turn>.976 && Moved<9.)return;
    if(Turn>.96 && Moved<10000. && Now-Pond.Last<.056)return;
    if(!Pond.View->TextureTarget) {
        auto* RT=NewObject<UTextureRenderTarget2D>(Pond.View.Get());
        RT->ClearColor=FLinearColor(0,0,0,1);
        const int Unit=&Pond==&Still?512:256;
        RT->InitCustomFormat(3*Unit,2*Unit,PF_FloatRGBA,false);
        Pond.View->TextureTarget=RT;
        Pond.View->FOVAngle=111.f;
        for(const auto& Mesh:Pond.Reflected)Pond.View->ShowOnlyComponent(Mesh);
        Pond.Surface->SetTextureParameterValue(TEXT("StreetMirror"),RT);
    }
    Pond.Eye=LocalEye;
    Pond.Forward=Fwd;
    Pond.Last=Now;
    LocalEye.Z=2.*SurfaceZ-LocalEye.Z;
    const FQuat Reflected=FRotationMatrix::MakeFromXY(Fwd,Right).ToQuat();
    Pond.View->SetRelativeLocationAndRotation(LocalEye,Reflected);
    const double K=.5/FMath::Tan(FMath::DegreesToRadians(.5*Pond.View->FOVAngle));
    const auto SetAxis=[&](FName Name,FVector V){
        Pond.Surface->SetVectorParameterValue(Name,FLinearColor(float(V.X),float(V.Y),float(V.Z),0.f));
    };
    SetAxis(TEXT("MirrorForward"),Fwd);
    SetAxis(TEXT("MirrorAcross"),Reflected.GetAxisY()*K);
    SetAxis(TEXT("MirrorVertical"),Reflected.GetAxisZ()*(-K*1.5));
    Pond.View->CaptureSceneDeferred();
}

void UStationCity::UpdateGinkgo(FVector WorldEye)
{
    if(!Station)return;
    const auto Frame=GinkgoStreet::Frame()*Station->WheelFrame();
    const auto Eye=Frame.InverseTransformPosition(WorldEye);
    UpdateWaterView(Canal,Frame,Eye);
    for(auto* Pond:{&Tidal,&Still}) {
        if(!Pond->View)continue;
        const auto& Base=Pond->View->GetAttachParent()->GetComponentTransform();
        UpdateWaterView(*Pond,Base,Base.InverseTransformPosition(WorldEye));
    }
    const bool Near=Eye.SizeSquared()<FMath::Square(StreetCollides?12800.:10600.);
    if(StreetCollides!=Near) {
        StreetCollides=Near;
        for(auto& Body:StreetBodies)Body->SetCollisionEnabled(Near?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    }
    if(Near && Station->Residence)for(const auto& Pair:BedsideLights) {
        const bool On=!Station->Residence->Setting(Pair.Key);
        if(Pair.Value->IsVisible()!=On)Pair.Value->SetVisibility(On);
    }
}

void StationLife::FLayout::InstallStreet()
{
    using namespace GinkgoStreet;
    const auto Anchor=Frame();
    auto Sign=[&](FVector At,double Yaw,const FString& Caption,float Size) {
        Signs.Add({1,FTransform(FRotator(0,Yaw,0),At*100.)*Anchor,Caption,Size,FColor(255,215,145),false});
    };
    Sign({12.72,0,2.894},180,TEXT("GINKGO   /   201 - 306     ^"),12.f);
    Sign({22.446,0,5.275},180,TEXT("<   201 - 203       |       204 - 206   >"),10.f);
    Sign({22.446,0,8.78},180,TEXT("<   301 - 303       |       304 - 306   >"),10.f);
    Sign({7.,-30.091,4.16},-90,TEXT("GINKGO STREET   /   A22 WEST"),21.f);
    Sign({7.,30.091,4.16},90,TEXT("GINKGO STREET   /   A22 WEST"),21.f);
    Sign({7.,28.734,4.15},-90,TEXT("WEST GALLERY     /     A23"),15.f);
    Sign({7.,-28.734,4.15},90,TEXT("LANTERN COURT     /     LIFT 01"),15.f);
    const auto East=MeridianHabitat::DeckFrame(0,MeridianCity::RailAzimuth);
    Signs.Add({1,FTransform(FRotator::ZeroRotator,FVector(10184.,0.,315.))*East,
        TEXT("A    /    GLASS GARDEN     ^\nLIFT 01    /    GINKGO STREET    >"),19.f,FColor(255,228,164),false,true});
    Signs.Add({1,FTransform(FRotator(0.,180.,0.),FVector(10154.,0.,315.))*East,
        TEXT("CROSSLINE   A     /     KILN MARKET    ^"),17.f,FColor(176,236,220),false,true});
    auto Below=[&](double X,double Y,double H,double Yaw,const FString& Label,float Size,bool Clock=false){
        Signs.Add({1,FTransform(FRotator(0,Yaw,0),FVector(X,Y,H-ServiceDrop)*100.)*Anchor,
            Label,Size,FColor(249,228,175),Clock,true});
    };
    Below(11.95,-28.995,2.22,90,TEXT("SERVICE    /    01"),13.f);
    Below(11.95,28.995,2.22,-90,TEXT("GINKGO    /    LOCAL"),13.f);
    Below(8.905,CommonsY,2.56,0,TEXT("GINKGO COMMONS"),23.f);
    Below(8.905,CommonsY,2.231,0,TEXT("A22 WEST     /     STREET LEVEL"),11.f);
    Below(8.913,CommonsY-1.323,1.296,0,TEXT("01  STATION"),8.f);
    Below(8.913,CommonsY,1.296,0,TEXT("HOMES"),8.f);
    Below(8.913,CommonsY+1.323,1.296,0,TEXT("CLINIC"),8.f);
    Below(8.905,CommonsY,1.064,0,TEXT("201 - 306      /      EXIT  01   >"),13.f);
    Below(8.905,CommonsY,.698,0,TEXT("STATION TIME"),10.f,true);
    for(double Y:{-13.18,2.991,14.91}){
        Below(12.03,Y+.104,2.926,90,TEXT("EXIT 01   /   STREET + CROSSLINE    ^"),13.f);
        Below(12.03,Y-.104,2.926,-90,Y<0?TEXT("GINKGO COMMONS    /    A22"):TEXT("L01    /    WEST LINE"),14.f);
    }
    Below(22.733,CrossingY-1.99,1.893,180,TEXT("<  01"),13.f);
    Below(22.733,-25.2,1.893,180,TEXT("A22    /    LOCAL\nPLATFORM    >"),18.f);
    Below(21.568,-25.2,3.042,0,TEXT("01   STREET    ^"),13.f);
    Below(21.343,-25.2,3.042,180,TEXT("LOCAL     /    01"),13.f);
    // The approach and standing return are on the landing, clear of the planting.
    auto Point=[&](double X,double Y,double Z){return Anchor.TransformPosition(FVector(X,Y,Z-ServiceDrop)*100.);};
    // The three banks match the two door pockets in GinkgoTransit.car.
    // Return a standing passenger to the aisle, never to a threshold.
    FirstCoachSeat=Devices.Num();
    for(int Car=0;Car<2;++Car)for(double Side:{-1.,1.}){
        int Index=0;
        auto Bank=[&](double From,double To,int Rows){
            for(int Row=0;Row<Rows;++Row)for(double Half:{-.319,.319}){
                const double Y=(Car?SecondCarY:FirstCarY)+From+(To-From)*(Row+.5)/Rows+Half;
                const auto Id=FName(*FString::Printf(TEXT("LOCAL/%02d/%s%02d"),Car+1,Side<0?TEXT("L"):TEXT("R"),++Index));
                Devices.Add({Id,1,EAction::Sit,Point(LocalRailX+Side*.902,Y,.765),
                    Point(LocalRailX,Y,LocalFloor+1.75),Point(LocalRailX+Side*1.045,Y,1.566),
                    Anchor.GetUnitAxis(EAxis::X)*(-Side),NAME_None});
            }
        };
        Bank(-7.912,-DoorOffset-DoorHalf,2);
        Bank(-DoorOffset+DoorHalf,DoorOffset-DoorHalf,4);
        Bank(DoorOffset+DoorHalf,7.912,2);
    }
    CoachSeats.Reset();
    CoachSeats.Append(Devices.GetData()+FirstCoachSeat,Devices.Num()-FirstCoachSeat);
    for(int I=0;I<2;++I){
        const double Y=CommonsY+(I?4.62:-4.62);
        Devices.Add({FName(I?TEXT("LOCAL/BENCH02"):TEXT("LOCAL/BENCH01")),1,EAction::Sit,
            Point(9.157,Y,.719),Point(10.325,Y,1.75),Point(9.137,Y,1.389),Anchor.GetUnitAxis(EAxis::X),NAME_None});
    }
    for(int I=0;I<6;++I){
        const int Bay=Plots[I];
        const double Y=Pitch*Bay;
        Sign({12.76,Y,2.837},180,Facades[I],12.f);
        for(int Level=1;Level<=2;++Level){
            const FVector Base(Front,Y,Rise*Level);
            auto At=[&](FVector P){return Anchor.TransformPosition((P+Base)*100.);};
            auto Device=[&](const TCHAR* Code,EAction Action,FVector Touch,FVector Stand,FVector Seat={},FVector Face=-FVector::XAxisVector){
                const FName Id=Key(Level,Bay,Code);
                Devices.Add({Id,1,Action,At(Touch),At(Stand),At(Seat),Anchor.TransformVectorNoScale(Face),NAME_None});
                return Id;
            };
            const auto Id=Device(TEXT("ENTRY"),EAction::FlatDoor,{7.12,-.283,1.244},{8.27,.22,1.75});
            auto Leaf=[&](double Dy){return FTransform(Anchor.GetRotation(),At({7.146,.30+Dy,.009}));};
            Props.Add({TEXT("GinkgoDoor"),Id,1,Leaf(0.),Leaf(1.873),EMotion::Toggle,true,126.f});
            Sign(Base+FVector(7.306,-1.22,1.587),0,FString::Printf(TEXT("%d%02d"),Level+1,I+1),14.f);
            Sign(Base+FVector(7.313,-.708,1.213),0,TEXT("F"),8.f);
            Device(TEXT("LIGHT"),EAction::Reading,{1.168,2.526,1.622},{1.664,1.53,1.772});
            Device(TEXT("BED"),EAction::Rest,{2.193,2.271,.799},{2.234,1.411,1.772},{2.22,2.531,1.627},-FVector::YAxisVector);
            Device(TEXT("VIEW"),EAction::Sit,{2.267,.151,.764},{3.036,.24,1.772},{2.055,.175,1.347});
            Device(TEXT("TAP"),EAction::Hands,{4.526,-2.674,1.248},{4.482,-1.632,1.772});
        }
    }
}

