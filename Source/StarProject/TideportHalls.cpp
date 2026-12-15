#include "StationCity.h"
#include "GinkgoStreet.h"
#include "MeridianStationMesh.h"
#include "SurveyOrbitalStation.h"
#include "Components/RectLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"

// All light sources and all authored pieces inherit the local deck pose.
// Channel 2 lets each glazed hall have a different time of day without
// tinting the underlying train or the neighbouring buildings.
namespace Tideport
{
void Panel(USceneComponent* Parent,FVector At,FVector Aim,float Power,float R,FLinearColor Hue,
           float Width,float Height,bool Shadow=false)
{
    auto* Light=NewObject<URectLightComponent>(Parent->GetOwner());
    Light->SetupAttachment(Parent);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocationAndRotation(At*100.,Aim.Rotation());
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetLightingChannels(false,false,true);
    Light->SetIntensity(Power);
    Light->SetAttenuationRadius(R*100.f);
    Light->SetSourceWidth(Width*100.f);
    Light->SetSourceHeight(Height*100.f);
    Light->SetLightColor(Hue);
    Light->SetSpecularScale(Shadow?.29f:.15f);
    Light->SetCastShadows(Shadow);
    Light->MaxDrawDistance=Shadow?5900.f:8100.f;
    Light->MaxDistanceFadeRange=1500.f;
    Light->RegisterComponent();
}
const FLinearColor Amber(1.f,.53f,.218f),Pearl(.77f,.88f,1.f);

// Store instances in deck coordinates. A bed and its foliage always share the
// moving frame, including in the water reflection. Only the actual planters
// have collision. Batch by species so a row of beds needs one render component.
struct FPlanting
{
    TMap<FString,TArray<FTransform>> Groups;
    void Put(const TCHAR* Species,FVector At,double Degrees=0.,double Scale=1.)
    {
        Groups.FindOrAdd(Species).Emplace(FRotator(0.,Degrees,0.),At*100.,FVector(Scale));
    }
    void Install(USceneComponent* Parent,FStationPond* Pond=nullptr) const
    {
        for(const auto& Pair:Groups) {
            const FString Path=TEXT("/Game/Survey/OrbitalStation/City/Ginkgo/SM_Ginkgo")+Pair.Key;
            auto* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
            if(!ensureMsgf(Asset,TEXT("Missing planting %s"),*Pair.Key))continue;
            auto* Plants=NewObject<UInstancedStaticMeshComponent>(Parent->GetOwner());
            Plants->SetupAttachment(Parent);
            Plants->SetMobility(EComponentMobility::Movable);
            Plants->SetStaticMesh(Asset);
            Plants->SetLightingChannels(false,false,true);
            Plants->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Plants->SetCanEverAffectNavigation(false);
            Plants->SetGenerateOverlapEvents(false);
            Plants->SetCullDistances(4600,6700);
            Plants->ComponentTags.Add(TEXT("Tideport"));
            Plants->AddInstances(Pair.Value,false,false,false);
            Plants->RegisterComponent();
            if(Pond)Pond->Reflected.Add(Plants);
        }
    }
    void Ring(const TCHAR* Species,FVector Centre,double Radius,int Count,double Scale)
    {
        for(int I=0;I<Count;++I) {
            const double A=2.*UE_DOUBLE_PI*I/Count;
            Put(Species,Centre+FVector(FMath::Cos(A),FMath::Sin(A),0)*Radius,
                A*180./UE_DOUBLE_PI,Scale*(.93+.12*FMath::Sin(I*1.82)));
        }
    }
};

void Lightwell(UStaticMeshComponent* Mesh,float Index)
{
    if(!Mesh)return;
    if(auto* PanelMaterial=Mesh->CreateDynamicMaterialInstance(0))
        PanelMaterial->SetScalarParameterValue(TEXT("Lightwell"),Index);
}

void UpperPlanting(USceneComponent* Base,int Stop)
{
    FPlanting P;
    // Each stair shelter frames a different concourse. Keep the station boards clear.
    for(double Y:{-20.38,-28.04})for(double X:{3.68,10.97})
        P.Put(TEXT("Garland"),{X,Y,4.018},Y>-24?90.:-90.,.869);
    if(Stop==1) {
        for(double Y:{-15.62,-11.31,-6.97})
            P.Put(TEXT("Garland"),{14.521,Y,4.132},180.,1.184);
    }
    P.Install(Base);
}

void Pools(USceneComponent* Base,FStationPond& Pond,bool Flow)
{
    FPlanting P;
    if(Flow) {
        for(auto Centre:{FVector(7.11,-12.244,.85),FVector(8.393,-7.,.85),FVector(12.73,-13.81,.85),
                         FVector(14.78,-11.31,.85),FVector(9.84,-14.86,.85),FVector(11.5,-8.83,1.98)}) {
            P.Put(TEXT("WaterIris"),Centre,Centre.X*32.,1.27);
            P.Put(TEXT("Hydrangeas"),Centre+FVector(-.237,.17,0.),Centre.Y*51.,.826);
        }
        for(double X:{2.93,5.11,7.31,14.46,17.81}) {
            const double S=FMath::Sin(UE_DOUBLE_PI*.5*(X-1.21)/19.65);
            P.Put(TEXT("Garland"),{X,-5.264-1.61*S,4.292+.572*S},-90.,1.096);
        }
    } else {
        P.Ring(TEXT("Hydrangeas"),{9.24,-9.619,.436},.951,5,1.047);
        P.Put(TEXT("TreeFern"),{9.726,-9.079,.439},-64.,.96);
        for(double A:{-.965,-.518,.236,.704,2.81,3.46}) {
            const FVector V(FMath::Cos(A),FMath::Sin(A),0);
            P.Put(TEXT("Hydrangeas"),FVector(10.6,-10.294,1.304)+V*8.65,A*127.,.52);
        }
    }
    P.Install(Base,&Pond);
}

void CourtGardens(USceneComponent* Court)
{
    FPlanting P;
    for(auto Tree:{FVector(55.27,10.67,0),FVector(75.5,2.66,0),FVector(55.56,-2.19,0)})
        P.Ring(TEXT("Hydrangeas"),Tree,.457,4,.774);
    for(int Level=0;Level<3;++Level)for(int Side:{-1,1}) {
        for(int J=0;J<5;++J) {
            const double X=54.567+5.196*J;
            const double Y=4+Side*7.984;
            if((J+Level)%3!=0)
                P.Put(TEXT("Garland"),{X,Y,4.27+3.506*Level},-90.*Side,1.316);
        }
    }
    P.Install(Court);
}

void CitrusBeds(USceneComponent* Base)
{
    FPlanting P;
    for(const double X:{3.64,18.46}) {
        const double Side=X>10.?-1.:1.;
        for(int J=0;J<4;J++) {
            const double Y=-16.47+4.21*J;
            for(int K=-1;K<=1;K++) {
                P.Put(TEXT("Marigolds"),{X+.509*Side,Y+K*1.094,1.008},X*9.+J*71.+K*47.,1.083+.166*FMath::Cos(double(K+J)));
                P.Put(TEXT("Hydrangeas"),{X-.463*Side,Y+.986*K,.938},X+J*133.+K*71.,.693);
            }
            P.Put(TEXT("Garland"),{X+1.032*Side,Y+.358*(J%2?1.:-1.),.937},Side>0.?0.:180.,.53);
        }
    }
    // Leave a clear stair, gallery aisle and long reading bench.
    P.Ring(TEXT("Marigolds"),{11.55,-9.97,.951},.54,5,.69);
    for(int J=0;J<9;J++)P.Put(TEXT("Garland"),{3.43+1.722*J,-17.214,5.913},90.,.89+.15*FMath::Sin(J*1.2));
    for(int J=0;J<5;J++) {
        const double Y=-16.788+J*2.45;
        P.Put(TEXT("Garland"),{17.082,Y,9.108},180.,.69);
        P.Put(TEXT("Garland"),{17.065,Y+.64,5.968},180.,.721);
        P.Put(TEXT("Marigolds"),{17.306,Y,6.198},47.*J,.55);
        P.Put(TEXT("Garland"),{20.15,Y+.633,8.936},180.,.612);
    }
    for(int J=0;J<6;J++) {
        const double V=-15.936+2.45*J;
        P.Put(TEXT("Garland"),{17.042,V,9.182},180.,1.136);
        P.Put(TEXT("Garland"),{17.077,V,7.004},180.,.601);
        P.Put(TEXT("Hydrangeas"),{17.136,V,7.016},168.,.389);
    }
    for(double X:{3.772,8.98,14.21}) {
        P.Put(TEXT("Marigolds"),{X,-17.375,6.218},33.*X,.528);
        P.Put(TEXT("Garland"),{X,-17.22,9.216},90.,1.06);
    }
    for(double X:{5.7,10.92,15.968})P.Put(TEXT("Garland"),{X,-17.286,9.112},90.,1.34);
    for(double Y:{-16.9,-14.456,-7.105,-4.655})
        P.Put(TEXT("Hydrangeas"),{20.47,Y,7.306},Y*93.,.361);
    P.Install(Base);
    for(double X:{5.49,11.45,17.6})Panel(Base,{X,-18.516,8.433},{.12,.39,-1},117,6,Amber,1.38f,.71f);
    for(double Y:{-15.82,-10.96,-6.06}) {
        Panel(Base,{18.27,Y,8.493},{.29,.016,-1},78,5,{1.f,.711f,.421f},1.49f,.68f);
        Panel(Base,{14.227,Y-1.36,9.543},{.951,.37,-.53},397,12,{1.f,.819f,.571f},.72f,.6f,true);
    }
    Panel(Base,{19.96,-9.88,8.162},{-.36,.0,-1},54,3.41f,Amber,3.74f,.24f);
    Panel(Base,{13.43,-13.66,6.726},{.51,.26,-1},429,10,Pearl,2.04f,1.2f);
}

void WinterGarden(USceneComponent* Base)
{
    FPlanting P;
    for(int I=0;I<3;++I) {
        const double Y=5.97+I*7.31;
        // Keep the door sectors empty, with basket overhang only below the rim.
        P.Ring(TEXT("Garland"),{-8.542,Y,4.962},2.208,12,.866);
        for(int Side:{-1,1}) {
            if(I<2 && Side==1)continue;
            for(int J=-2;J<=2;++J) {
                const double T=J*.316;
                const FVector Bed(-8.542+Side*1.812*FMath::Cos(T),Y+1.812*FMath::Sin(T),5.877);
                P.Put(I==0?TEXT("Marigolds"):TEXT("Hydrangeas"),Bed,J*31.+I*124.,.793+.111*FMath::Cos(1.31*J));
                if(J%2!=0) {
                    P.Put(TEXT("WaterIris"),Bed+FVector(.04*Side,.037,-.034),J*54.,.664);
                    P.Put(TEXT("Garland"),Bed+FVector(-.413*Side,.0,.008),Side>0?180.:0.,.391);
                    P.Put(TEXT("TreeFern"),Bed+FVector(.13*Side,.0,.017),J*38.,.479);
                }
            }
        }
        P.Put(TEXT("TreeFern"),{-10.176,Y,5.877},37.+73*I,.84);
        for(double S:{-1.,1.})P.Put(TEXT("Garland"),{-8.542+1.926*S,Y+.264,7.736},S<0?0.:180.,.878);
        if(I<2) {
            for(int K=-3;K<=3;K++)P.Put(TEXT("Marigolds"),{-6.795,Y+.208*K,6.778},K*62.,.168);
            P.Put(TEXT("Hydrangeas"),{-6.963,Y,6.506},64.*I,.266);
        }
        if(I==0 || I==2) {
            const FVector Tree(-8.542,Y+(I?1.725:-1.725),5.917);
            P.Ring(TEXT("Hydrangeas"),Tree,.43,5,.677);
            P.Put(I?TEXT("Magnolia"):TEXT("Citrus"),Tree,I?91.:108.,I?.614:.609);
        }
        Panel(Base,{-8.881,Y+.336,8.683},{.11,.08,-1.},119,6,Pearl,1.43f,1.05f);
        if(I<2)Panel(Base,{-7.164,Y,7.046},{.16,0,-1.},34,2.6f,Amber,1.23f,.097f);
        P.Ring(TEXT("Hydrangeas"),{-9.23,Y,.614},1.017,7,.94);
        P.Put(TEXT("TreeFern"),{-9.813,Y+.716,.607},117.*I,1.083);
        P.Put(TEXT("TreeFern"),{-8.896,Y-.981,.607},77.*I,.86);
        for(int S:{-1,1})P.Put(TEXT("Garland"),{-9.113,Y+1.407*S,.612},90.*S,.56);
    }
    for(int I=0;I<4;++I) {
        const double Y=5.227+I*5.43;
        for(double D:{-1.67,.0,1.67})P.Put(TEXT("Garland"),{-11.015,Y+D,5.968},0.,1.12);
        P.Put(TEXT("Garland"),{-11.015,Y,1.96},0.,1.348);
        Panel(Base,{-10.605,Y,4.316},{.98,-.02,-.64},92,8,Amber,1.22f,.77f);
    }
    for(int I=1;I<4;I++)for(int J=0;J<3;J++)
        P.Put(TEXT("Garland"),{-8.39+J*1.47,2.51+I*5.43+.233,9.813},90.,.906);
    for(double X:{-9.81,-8.233,-5.57,-3.954})
        P.Put(TEXT("Garland"),{X,24.087,4.968},-90.,1.04);
    P.Install(Base);
}

}

UStaticMeshComponent* UStationCity::Landmark(USceneComponent* Parent,const TCHAR* Name,FVector M,double Yaw,double Size)
{
    const FString Path=FString(TEXT("/Game/Survey/OrbitalStation/City/Ginkgo/SM_Ginkgo"))+Name;
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
    if(!ensureMsgf(Mesh,TEXT("Missing station landmark %s"),Name))return nullptr;
    auto* C=NewObject<UStaticMeshComponent>(Station);
    C->SetupAttachment(Parent);
    C->SetMobility(EComponentMobility::Movable);
    C->SetRelativeLocationAndRotation(M*100.,FRotator(0,Yaw,0));
    C->SetRelativeScale3D(FVector(Size));
    C->SetStaticMesh(Mesh);
    C->SetLightingChannels(false,false,true);
    C->SetCollisionEnabled(Mesh->GetBodySetup() && Mesh->GetBodySetup()->AggGeom.GetElementCount()
        ?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    C->SetCollisionResponseToAllChannels(ECR_Block);
    C->SetGenerateOverlapEvents(false);
    C->SetCanEverAffectNavigation(false);
    C->SetCullDistance(17600.);
    C->ComponentTags.Add(TEXT("Tideport"));
    C->RegisterComponent();
    return C;
}

void UStationCity::BuildPassengerHalls(USceneComponent* Wheel)
{
    using namespace Tideport;
    const TCHAR* const Sites[]={TEXT("Meridian"),TEXT("FruitCourt"),TEXT("TidalCourt"),TEXT("StillCourt")};
    const FLinearColor Skylight[]={{.36f,.596f,1.f},{1.f,.788f,.474f},{.569f,.931f,1.f},{.725f,.47f,.791f}};
    static_assert(UE_ARRAY_COUNT(Sites)+1==GinkgoStreet::Stops && UE_ARRAY_COUNT(Skylight)==UE_ARRAY_COUNT(Sites));
    for(int I=1;I<GinkgoStreet::Stops;++I) {
        auto* Base=NewObject<USceneComponent>(Station);
        Base->SetupAttachment(Wheel);
        Base->SetRelativeTransform(GinkgoStreet::Frame(I));
        Base->RegisterComponent();
        auto* Rib=Landmark(Base,TEXT("Arcade"));
        auto* Hall=Landmark(Base,Sites[I-1]);
        UpperPlanting(Base,I);
        const auto Sky=Skylight[I-1];
        for(double Y:{-15.4,-6.96}) {
            Panel(Base,{.68,Y-1.67,8.53},{1.,.5,-.78},I==2?1750.f:I==4?650.f:1230.f,23.f,Sky,I==2?.74f:2.15f,I==2?.58f:1.47f,true);
            Panel(Base,{7.23,Y,11.68},{0,0,-1},I==2?163.f:271.f,17.f,Sky,6.f,3.4f);
            Panel(Base,{16.93,Y,11.68},{0,0,-1},I==2?173.f:346.f,16,I==1?Pearl:Amber,4.26f,1.94f);
            Panel(Base,{6.61,Y,2.04},{-1,0,.24},154,9,Amber,2.6f,.8f);
        }
        Panel(Base,{6.91,-5.1,6.1},{0,1,-.48},166,7.2f,Pearl,3.5f,1);
        Panel(Base,{10.67,-18.78,6.42},{0,1,-.77},342,17,Amber,5.7f,1.34f);
        if(I==1) {
            for(double Y:{-14.83,-10.49,-6.15})for(double H:{0.,4.14}) {
                Panel(Base,{16.28,Y,3.42+H},{.8,.1,-.63},157,6,Amber,2.25f,.49f);
                Panel(Base,{16.76,Y+.813,1.086+H},{0,0,-1},19,2.2f,Amber,.29f,.19f);
            }
            Panel(Base,{7.26,-16.82,9.66},{.08,1,-.54},942,15,{1.f,.71f,.36f},1.08f,.83f,true);
            Panel(Base,{16.39,-23.1,6.73},{.23,.52,-1},372,13,Amber,2.5f,1.4f);
        } else if(I==2) {
            auto* Loft=Landmark(Base,TEXT("FruitLoft"));
            if(Loft)Loft->ComponentTags.Add(TEXT("GardenStair"));
            Lightwell(Loft,3.f);
            Lightwell(Landmark(Base,TEXT("TeaHouse")),3.f);
            Lightwell(Hall,1.f);
            CitrusBeds(Base);
            for(double X:{3.64,18.46})for(int J=0;J<4;++J)
                Landmark(Base,TEXT("Citrus"),{X,-16.47+4.21*J,.933},J*93.+X*17.,1.13+.142*FMath::Cos(J*1.87+X));
            Landmark(Base,TEXT("Citrus"),{11.55,-9.97,.938},17.,1.186);
            for(double X:{8.78,14.32})
                Panel(Base,{X,-9.97,3.251},{.0,.0,-1},71,7,Amber,1.67f,2.07f);
        } else {
            const bool Flow=I==3;
            Landmark(Base,Flow?TEXT("TidalBase"):TEXT("StillBase"));
            auto& Pond=Flow?Tidal:Still;
            Pond.Centre={1060.,-1029.4,Flow?66.7:20.6};
            Pond.HalfExtent={555.,555.};
            Pond.Reflected.Add(Rib);
            Pond.Reflected.Add(Hall);
            Pools(Base,Pond,Flow);
            auto* Sheet=Landmark(Base,Flow?TEXT("TidalSheet"):TEXT("StillSheet"));
            if(Sheet) {
                Sheet->SetCastShadow(false);
                SetupPond(Pond,Sheet);
            }
            if(Flow) {
                Pond.Reflected.Add(Landmark(Base,TEXT("Spill")));
                Panel(Base,{12.21,-13.17,5.411},{-.28,.55,-1},692,12,{.58f,1.f,.97f},2.64f,1.f,true);
                Panel(Base,{11.6,-9.31,2.75},{0,0,1},715,16,{.31f,.85f,1.f},6.f,4.f);
            } else {
                Pond.Reflected.Add(Landmark(Base,TEXT("Magnolia"),{9.24,-9.619,.5},74.,1.91));
                for(double A:{-.94,-.518,-.097,.32,.74,2.61,3.03,3.43}) {
                    const FVector V(FMath::Cos(A),FMath::Sin(A),0);
                    Panel(Base,FVector(10.6,-10.294,1.61)+V*8.45,-V-FVector::UpVector,31,3.74f,Amber,.52f,.22f);
                }
                Panel(Base,{1.19,-12.71,3.57},{1.,.65,-.29},537,18,{1.f,.394f,.172f},2.8f,.86f,true);
            }
        }
    }
}


void UStationCity::BuildPlatformWing(USceneComponent* Parent,bool Garden)
{
    using namespace Tideport;
    auto* Wing=Landmark(Parent,TEXT("PlatformWing"));
    if(Garden) {
        Landmark(Parent,TEXT("Fanlight"));
        Lightwell(Landmark(Parent,TEXT("SkyPods")),4.f);
        Lightwell(Wing,2.f);
        WinterGarden(Parent);
    } else {
        FPlanting P;
        for(double Y:{6.09,13.38,20.67})
            P.Ring(TEXT("Garland"),{-8.98,Y,2.88},1.911,8,.569);
        P.Install(Parent);
    }
    auto* Room=Landmark(Parent,Garden?TEXT("Orangery"):TEXT("Kilns"));
    if(Garden && Room) {
        Room->ComponentTags.Add(TEXT("GardenStair"));
        Lightwell(Room,4.f);
    }
    for(int I=0;I<3;++I) {
        const double Y=5.97+7.31*I;
        if(Garden) {
            Landmark(Parent,TEXT("Magnolia"),{-9.23,Y,.584},72.+I*105,1.084);
            Panel(Parent,{-2.98,Y-2.36,8.94},{-.62,.42,-.81},834.f,16.f,{1.f,.834f,.599f},.67f,.56f,true);
            Panel(Parent,{-8.16,Y,4.812},{.34,0,-1},69.f,8.f,{.75f,1.f,.89f},2.45f,1.36f);
        } else {
            Panel(Parent,{-8.79,Y,2.514},{.4,0,-1},187.f,6.f,Amber,1.76f,1.05f,true);
            Panel(Parent,{-4.47,Y-2.47,3.696},{-.97,.74,.23},352.f,11.f,{1.f,.67f,.344f},1.82f,.77f);
        }
        Panel(Parent,{-5.16,Y,8.685},{0,0,-1},Garden?196.f:294.f,13.f,Garden?Pearl:FLinearColor(.54f,.698f,1.f),4.38f,1.16f);
    }
    Panel(Parent,{-6.11,6.174,4.012},{0,-1,-.71},233,9,Garden?Pearl:Amber,2.15f,.6f);
}


void UStationCity::BuildPortHalls(USceneComponent* Hub,USceneComponent* Court,USceneComponent* Yard,USceneComponent* Ship)
{
    using namespace Tideport;
    Landmark(Car,TEXT("Crossline"));
    Panel(Car,{0.,0.,2.87},{.0,.0,-1},138,8,Pearl,2.11f,1.53f);
    for(double S:{-1.,1.}) {
        Panel(Car,{S*4.17,4.86,4.28},{-S,.28,-1.},208,10,{1.f,.82f,.57f},2.91f,1.25f);
        Panel(Car,{0.,10.15*S,2.73},{0,-S,-.46},192,7,Pearl,1.74f,.83f);
    }
    Landmark(Court,TEXT("LightCourt"));
    CourtGardens(Court);
    for(double X:{56.,65.,74.}) {
        Panel(Court,{X,3.6,9.3},{0,0,-1},1020,17,Amber,4.69f,2.47f,true);
        for(double S:{-1.,1.})
            Panel(Court,{X,4.+S*4.52,10.81},{.13,S,-.69},765,15,Amber,5.32f,2.52f);
    }
    Panel(Court,{75.91,-3.14,6.93},{-.7,.7,-1.},562,16,{1.f,.73f,.486f},2.76f,1.47f);
    for(auto V:{FVector(55.27,10.67,0),FVector(75.5,2.66,0),FVector(55.56,-2.19,0)})
        Landmark(Court,TEXT("Magnolia"),V,V.X*3.,1.24);

    Landmark(Hub,TEXT("Rotunda"));
    Landmark(Hub,TEXT("Collar"));
    Landmark(Hub,TEXT("Tender"));
    // The dock is fixed to the spine, so the new glazing cannot be part of the rotating window mesh.
    using namespace MeridianStation;
    auto* Pane=NewObject<UProceduralMeshComponent>(Station);
    Pane->SetupAttachment(Station->ResidenceParent(0));
    Pane->SetMobility(EComponentMobility::Movable);
    Pane->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Pane->SetCollisionResponseToAllChannels(ECR_Block);
    Pane->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    Pane->SetCastShadow(false);
    Pane->SetMaterial(0,Station->WindowMesh()->GetMaterial(0));
    auto Corner=[](double Y,double Z){return FVector(PadCenterX-GalleryHalfWidth,Y,DeckZ+Z)*100.;};
    Pane->CreateMeshSection_LinearColor(0,{Corner(ShuttleStart,.76),Corner(ShuttleEnd,.76),Corner(ShuttleEnd,3.58),Corner(ShuttleStart,3.58)},
        {0,2,1,0,3,2},{FVector::ForwardVector,FVector::ForwardVector,FVector::ForwardVector,FVector::ForwardVector},
        {{0,0},{1,0},{1,1},{0,1}},TArray<FLinearColor>(),TArray<FProcMeshTangent>(),true);
    Pane->RegisterComponent();
    for(double X:{16.,24.,32.,40.,48.}) {
        Panel(Hub,{X,6.1,13.24},{0,0,-1},1490,23,Pearl,6.42f,3.96f);
        for(double S:{-1.,1.})
            Panel(Hub,{X,6.1+S*1.18,4.39},{0,S,.44},823,17,{1.f,.79f,.529f},4.32f,2.27f);
    }
    Panel(Hub,{46.,6.81,8.46},{1,.06,-.12},1692,18,Pearl,4.8f,3.2f);
    for(int J=0;J<8;++J) {
        const double Y=GalleryBayCenter(J)-44.2;
        Panel(Hub,{.02,Y,3.65},{0,-.4,-1},226,11,{1.f,.698f,.382f},2.69f,1.71f);
        if(J>=ShuttleFirstBay && J<ShuttleEndBay)
            Panel(Hub,{-3.92,Y,3.95},{-.89,.31,-.58},473,13,{1.f,.808f,.632f},4.6f,1.88f,true);
    }
    Landmark(Yard,TEXT("KeelWalk"));
    for(const auto* Name:{TEXT("Liner"),TEXT("HullFit"),TEXT("KeelDock")})
        if(auto* Part=Landmark(Ship,Name))Part->SetCullDistance(92000.);
    for(double Y:{-54.,-27.,-1.,24.,46.}) {
        Panel(Ship,{-15.7,Y,-2.57},{.87,-.15,-1},1720,19,Amber,4.8f,2.f);
        Panel(Ship,{.64,Y,24.39},{.2,.28,1.},5750,36,Pearl,6.1f,2.5f);
        Panel(Ship,{11.63,Y,13.711},{.982,.282,-.6},3040,31,Amber,4.63f,2.6f);
    }
    for(double Y:{-54.,-33.,-12.,9.,30.,51.}) {
        Panel(Ship,{-21.4,Y-5.,17.9},{1.,.32,-.66},3064,46,{1.f,.819f,.642f},7.7f,3.5f);
        Panel(Ship,{-14.,Y,-3.1},{.59,.21,.91},529,29,Pearl,4.46f,1.52f);
    }
    for(double Y:{-31.,-17.,-4.,11.})
        Panel(Ship,{-6.25,Y,8.67},{-.65,.26,-1},448,16,Amber,3.84f,1.21f);
    for(auto V:{FVector(113,-26,4.4),FVector(113,-10,4.4),FVector(177,11,4.4)})
        Panel(Yard,V,{0,0,-1},362,14,Amber,4.31f,1.33f);
}

// Beds on the four West Line platforms, trellis and wall pockets in all
// eight link bays. The walking gauge and the call boards stay unchanged.
void UStationCity::BuildPlatformPlanting(USceneComponent* Base,int Stop)
{
    using namespace Tideport;
    using namespace GinkgoStreet;
    if(Stop) {
        FPlanting P;
        for(double Y:{-13.86,-5.36,3.14,11.64,20.14,26.66}) {
            for(double T:{-.883,.0,.883})
                P.Put(Stop==2?TEXT("Marigolds"):TEXT("Hydrangeas"),{8.918,Y+T,.589},Y*39.+T*121.,.739);
            P.Put(TEXT("Garland"),{8.664,Y,3.408},0.,.772);
        }
        P.Install(Base);
        return;
    }
    for(int Bay=0;Bay<LinkBays;Bay++) {
        const double X=LinkStart+(Bay+.5)*BayLength;
        auto* Frame=Landmark(Base,TEXT("Colonnade"),{X,CrossingY,0.});
        if(!Frame)continue;
        Frame->SetCullDistance(10800.);
        FPlanting P;
        for(int I=0;I<6;I++) {
            const double U=BayLength*((I+.5)/6.-.5);
            for(int Side:{-1,1}) {
                P.Put(TEXT("Garland"),{U,Side*1.435,2.524},-90.*Side,.583+.082*((Bay+I+Side+1)%3));
                if((I+Bay+Side)%3==0)
                    P.Put(Bay%2?TEXT("Marigolds"):TEXT("Hydrangeas"),{U+.851*Side,1.466*Side,2.531},U*72.,.394);
            }
        }
        P.Install(Frame);
    }
}

void UStationCity::BuildPromenades(USceneComponent* Park,USceneComponent* Market)
{
    using namespace Tideport;
    FPlanting Garden,Street;
    for(int I=-2;I<=2;I++) {
        const double Y=I*6.58;
        Landmark(Park,TEXT("Arbor"),{0.,Y,0.});
        for(double D:{-1.88,0.,1.88}) {
            Garden.Put(TEXT("Garland"),{93.823,Y+D,3.944},0.,1.04);
            Garden.Put(TEXT("Garland"),{89.929,Y+D,3.968},0.,.973);
        }
        Panel(Park,{91.87,Y-1.386,3.65},{.29,.21,-1},275,10,{1.f,.837f,.621f},1.83f,.68f,I%2==0);
    }
    for(const FVector Bed:{FVector(95.2,-14.7,0),FVector(98.45,17,0),FVector(95.4,1.11,0)}) {
        Garden.Ring(TEXT("Hydrangeas"),Bed+FVector(0,0,.35),.869,6,.824);
        Garden.Put(TEXT("TreeFern"),Bed+FVector(-.51,-.375,.35),Bed.Y*25.,1.244);
    }
    for(double Y:{-15.,11.})for(int I=-1;I<=1;I++)
        Garden.Put(TEXT("Marigolds"),{97.63,Y+I,.494},I*91.,1.13);
    Garden.Install(Park);

    Landmark(Market,TEXT("Bazaar"));
    for(double Y:{-33.,-21.5,-10.,1.5,13.,23.16}) {
        const double X=Y< -15.?91.47:Y<7.?91.05:91.73;
        for(double D:{-1.75,1.75})
            Street.Put(TEXT("Garland"),{X+2.756,Y+D,4.235},0.,.671);
        Panel(Market,{X+3.13,Y-1.92,4.447},{-.713,.54,-1},428,13,Amber,2.68f,1.21f);
        if(Y>-15.) {
            const double S=Y==-10.||Y==13.?-1.:1.;
            Street.Put(TEXT("Marigolds"),{X+.511,Y+3.873*S,3.514},Y*36.,.98);
            Panel(Market,{X+1.621,Y+3.873*S,3.917},{-.348,0.,-1.},119,6,Amber,1.3f,.53f);
        }
    }
    Street.Install(Market);
}
