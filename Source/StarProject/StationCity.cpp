#include "StationCity.h"
#include "GinkgoStreet.h"
#include "GinkgoExchange.h"
#include "SurveyMode.h"
#include "SurveyOrbitalStation.h"
#include "MeridianStationMesh.h"
#include "HabitatRotorMesh.h"
#include "StationResidence.h"
#include "SurveyOrbitSystem.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Components/RectLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

using namespace MeridianCity;
namespace
{
UTextRenderComponent* Board(AActor* Owner,USceneComponent* Parent,FVector Metres,double Yaw,
                            const FString& Message,float Size,FColor Tint,const TCHAR* Reverse=nullptr)
{
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/UnlitText"));
    auto Face=[&](USceneComponent* Mount,FVector Location,double Angle,const FString& Wording) {
        auto* Text=NewObject<UTextRenderComponent>(Owner);
        Text->SetupAttachment(Mount);Text->SetRelativeLocation(Location);Text->SetRelativeRotation(FRotator(0,Angle,0));
        Text->SetHorizontalAlignment(EHTA_Center);Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetWorldSize(Size);Text->SetTextRenderColor(Tint);Text->SetText(FText::FromString(Wording));
        Text->SetTextMaterial(Material);Text->SetCastShadow(false);Text->SetCullDistance(30000.f);Text->RegisterComponent();
        return Text;
    };
    auto* T=Face(Parent,Metres*100.,Yaw,Message);
    if(Reverse)Face(T,{-9.2,0,0},180.,Reverse);
    if(Size>=9.) {
        TArray<FString> Lines;Message.ParseIntoArrayLines(Lines);int Rows=Lines.Num();
        if(Reverse) {
            TArray<FString> BackLines;FString(Reverse).ParseIntoArrayLines(BackLines);
            Rows=FMath::Max(Rows,BackLines.Num());Lines.Append(BackLines);
        }
        int Letters=Message.IsEmpty()?27:0;
        for(const auto& Line:Lines)Letters=FMath::Max(Letters,Line.Len());
        const float W=Size*(.62f*Letters+2.f),H=Size*(1.27f*FMath::Max(1,Rows)+.65f);
        auto* Back=NewObject<UStaticMeshComponent>(Owner);Back->SetupAttachment(T);
        Back->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Survey/OrbitalStation/Residence/SM_SignBoard")));
        Back->SetRelativeLocation({-4.6,0,0});Back->SetRelativeScale3D({1.,W*.01,H*.01});
        Back->SetCollisionEnabled(ECollisionEnabled::NoCollision);Back->SetCastShadow(false);Back->SetCullDistance(18000.);Back->RegisterComponent();
    }
    return T;
}
URectLightComponent* Practical(AActor* Owner,USceneComponent* Parent,FVector At,float Flux,float Radius,FLinearColor Tint,float Width=2.4f)
{
    auto* L=NewObject<URectLightComponent>(Owner);L->SetupAttachment(Parent);L->SetRelativeLocation(At*100.);
    L->SetRelativeRotation(FRotator(-90,0,0));L->SetIntensityUnits(ELightUnits::Lumens);L->SetLightColor(Tint);
    L->SetIntensity(Flux);L->SetAttenuationRadius(Radius*100.);L->SetSourceWidth(Width*100.);L->SetSourceHeight(30.);
    L->SetCastShadows(false);L->SetSpecularScale(.12);L->MaxDrawDistance=14500.;L->MaxDistanceFadeRange=2200.;L->RegisterComponent();
    return L;
}
UAudioComponent* Loop(AActor* Owner,USceneComponent* Parent,FVector At,const TCHAR* Clip,float Radius)
{
    auto* A=NewObject<UAudioComponent>(Owner);A->bAutoActivate=false;A->SetupAttachment(Parent);A->SetRelativeLocation(At*100.);
    A->SetSound(LoadObject<USoundWave>(nullptr,*(FString(TEXT("/Game/Survey/OrbitalStation/City/S_"))+Clip)));
    FSoundAttenuationSettings Shape;Shape.bSpatialize=true;Shape.bAttenuate=true;
    Shape.AttenuationShapeExtents={220.,0,0};Shape.FalloffDistance=Radius*100.;A->AdjustAttenuation(Shape);
    A->RegisterComponent();return A;
}
}
UProceduralMeshComponent* UStationCity::Mount(EModule Type,USceneComponent* Parent,const FTransform& Base)
{
    UProceduralMeshComponent* Part;
    if(Type==EModule::Central)Part=NewObject<UProceduralMeshComponent>(Station);
    else {
        auto* OnWheel=NewObject<UHabitatRotorMesh>(Station);
        DeckMeshes.Add(OnWheel);Part=OnWheel;
    }
    Part->SetupAttachment(Parent);
    Part->SetRelativeTransform(Base);Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Part->SetCollisionResponseToAllChannels(ECR_Block);
    for(int I=0;I<MeridianStation::FirstDetailSection;++I)Part->SetMaterial(I,Station->RotorMesh()->GetMaterial(I));
    BuildModule(*Part,Type);
    for(int I=MeridianStation::FirstDetailSection;I<Part->GetNumSections();++I)
        Part->SetMaterial(I,Station->RotorMesh()->GetMaterial(0));
    Part->RegisterComponent();
    if(Type==EModule::Platform || Type==EModule::GardenPlatform || Type==EModule::Train || Type==EModule::Yard) {
        auto* G=NewObject<UHabitatRotorMesh>(Station);DeckMeshes.Add(G);G->SetupAttachment(Part);
        G->SetMobility(EComponentMobility::Movable);G->SetMaterial(0,Station->WindowMesh()->GetMaterial(0));
        G->SetCollisionEnabled(ECollisionEnabled::QueryOnly);G->SetCollisionResponseToAllChannels(ECR_Block);
        G->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);G->SetCastShadow(false);
        TArray<FVector> V,N;TArray<FVector2D> UV;TArray<int32> Ids;
        auto Pane=[&](FVector A,FVector B,FVector C,FVector D){
            const int First=V.Num();const auto Normal=((B-A)^(C-A)).GetSafeNormal();
            for(auto Pt:{A,B,C,D}){V.Add(Pt*100.);N.Add(Normal);}
            UV.Append({{0,0},{1,0},{1,1},{0,1}});Ids.Append({First,First+2,First+1,First,First+3,First+2});
        };
        if(Type==EModule::Train) {
            for(double X:{-2.13,2.13})for(auto Y:{FVector2D(-6.78,-1.39),FVector2D(1.39,6.78)})
                Pane({X,Y.X,.75},{X,Y.Y,.75},{X,Y.Y,2.68},{X,Y.X,2.68});
            for(double Y:{-6.75,6.75})Pane({-2.13,Y,1.18},{2.13,Y,1.18},{2.13,Y,2.55},{-2.13,Y,2.55});
        } else if(Type==EModule::Platform || Type==EModule::GardenPlatform){
            auto Side=[&](double Y,double A,double B){Pane({A,Y,.94},{B,Y,.94},{B,Y,3.60},{A,Y,3.60});};
            // A full-height pressure envelope leaves the platform door and ramp untouched.
            for(double X:{WingBack,WingScreen})
                Pane({X,WingStart,.45},{X,WingEnd,.45},{X,WingEnd,9.98},{X,WingStart,9.98});
            auto EndPane=[&](double Y,double Bottom) {
                Pane({WingBack,Y,Bottom},{WingScreen,Y,Bottom},{WingScreen,Y,9.98},{WingBack,Y,9.98});
            };
            EndPane(WingEnd,.85);
            EndPane(WingStart,3.63);
            Pane({WingBack,WingStart,9.98},{WingScreen,WingStart,9.98},{WingScreen,WingEnd,9.98},{WingBack,WingEnd,9.98});
            if(Type==EModule::GardenPlatform) {
                Side(-2.27,-11.95,GinkgoExchange::X-GinkgoExchange::Half);
                Side(-2.27,GinkgoExchange::X+GinkgoExchange::Half,-2.28);
            }else Side(-2.27,-11.95,-2.28);
        } else {
            for(double Y:{-2.01,2.01})for(auto X:{FVector2D(104.5,110.4),FVector2D(115.6,173.7)})
                Pane({X.X,Y,.03},{X.Y,Y,.03},{X.Y,Y,4.48},{X.X,Y,4.48});
            for(double X:{110.51,115.49})Pane({X,-30.1,0},{X,-2.1,0},{X,-2.1,4.4},{X,-30.1,4.4});
            Pane({179.96,-1.5,1.08},{179.96,17.4,1.08},{179.96,17.4,4.35},{179.96,-1.5,4.35});
        }
        G->CreateMeshSection_LinearColor(0,V,Ids,N,UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),true);
        if(Type==EModule::GardenPlatform) {
            V.Reset();N.Reset();UV.Reset();Ids.Reset();
            auto* Dew=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Survey/OrbitalStation/City/Ginkgo/M_TideportDew"));
            G->SetMaterial(1,Dew?Dew:Station->WindowMesh()->GetMaterial(0));
            for(int I=0;I<3;++I) {
                // Match the bronze ribs in UpperGardens.greenhouse. Only omit
                // panes facing an actual bridge. The same sections block the capsule.
                const FVector Centre(-8.542,5.97+7.31*I,5.32);
                auto Glass=[&](int J,double Height,double Radius=2.36){
                    const double A=2.*UE_DOUBLE_PI*J/48.;
                    return Centre+FVector(Radius*FMath::Cos(A),Radius*FMath::Sin(A),Height);
                };
                auto Cap=[&](int J,int K){
                    const double T=K*UE_DOUBLE_PI/28.;
                    return Glass(J,2.424+1.225*FMath::Sin(T),2.36*FMath::Cos(T));
                };
                for(int J=0;J<48;++J){
                    if(!((I<2 && J>=8 && J<16) || (I>0 && J>=32 && J<40)))
                        Pane(Glass(J,.0),Glass(J+1,.0),Glass(J+1,2.424),Glass(J,2.424));
                    for(int K=0;K<12;K+=2)
                        Pane(Cap(J,K),Cap(J+1,K),Cap(J+1,K+2),Cap(J,K+2));
                    if(J%2==0)Pane(Cap(J,12),Cap(J+1,12),Cap(J+2,12),Centre+FVector(0,0,3.649));
                }
                if(I<2) {
                    // Specimen cloches share the mist coating and sit over the potting benches.
                    auto Bell=[&](int J,int K) {
                        const double T=K*UE_DOUBLE_PI/20.,A=J*UE_DOUBLE_PI/16.;
                        const double R=.192*FMath::Cos(T);
                        return Centre+FVector(1.576+R*FMath::Cos(A),R*FMath::Sin(A),.966+.537*FMath::Sin(T));
                    };
                    for(int J=0;J<32;++J)for(int K=0;K<9;K++)
                        Pane(Bell(J,K),Bell(J+1,K),Bell(J+1,K+1),Bell(J,K+1));
                }
            }
            G->CreateMeshSection_LinearColor(1,V,Ids,N,UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),true);
        }
        G->RegisterComponent();
    }
    return Part;
}
void UStationCity::SetViewAnchor(FVector WorldEye)
{
    if(Station){StreamBuildings();UpdateGinkgo(WorldEye);}
    for(auto& Mesh:Landmarks) {
        const FVector Eye=Mesh->GetComponentTransform().InverseTransformPosition(WorldEye);
        Mesh->LocalViewAnchor=Eye.SizeSquared()<FMath::Square(33000.)?Eye:FVector::ZeroVector;
    }
    for(auto& Mesh:DeckMeshes) {
        const FVector Eye=Mesh->GetComponentTransform().InverseTransformPosition(WorldEye);
        const bool NearbyGuide=Mesh.Get()==Guideway && FMath::Abs(Eye.X)<35000. &&
            FMath::Abs(FVector2D(Eye.Y,Eye.Z).Size()-MeridianHabitat::FloorRadius*100.)<30000.;
        Mesh->LocalViewAnchor=NearbyGuide || Eye.SizeSquared()<FMath::Square(33000.)?Eye:FVector::ZeroVector;
    }
}
void UStationCity::BeginPlay()
{
    Super::BeginPlay();BuildCity();
}
void UStationCity::BuildCity()
{
    if(Ready())return;
    Station=CastChecked<ASurveyOrbitalStation>(GetOwner());
    auto* Fixed=Station->ResidenceParent(0);auto* Wheel=Station->ResidenceParent(1);
    auto* H=Mount(EModule::Central,Fixed,FTransform(FVector(410.,44.2,90.025)*100.));
    const FColor Amber(255,204,123),Mint(164,232,217),White(230,234,212);
    Board(Station,H,{6.46,2.12,3.18},180,TEXT("CENTRAL STATION  >"),15,Amber);
    Board(Station,H,{37.,6.,6.6},180,TEXT("CENTRAL STATION\nA  LANTERN COURT    /    B  KILN MARKET\n<  DOCK 01   &   LIFT 01"),35,Amber);
    Board(Station,H,{13.,2.95,2.68},0,TEXT("LIFT 01  <\nDOCK 01   /   RECEIVING"),20,Mint);
    InstallAtlas(H);
    for(double X:{19.,34.4,49.})Practical(Station,H,{X,6.,8.3},1850,22,{.75,.90,1.},5.);
    auto* C=Mount(EModule::Court,Wheel,MeridianHabitat::DeckFrame(0,0));
    Board(Station,C,{78.23,-5.48,3.30},0,TEXT("LANTERN COURT\n22 EAST  /  TEA & HOMES  ^\n22 WEST  /  GINKGO STREET  ^"),19,Mint,
        TEXT("LANTERN COURT\nLIFT 01  /  DOCK 01  ^"));
    Board(Station,C,{91.3,18.,2.84},-90,TEXT("GLASS GARDEN  ^\nCROSSLINE  A"),13,Mint);
    auto* P=Mount(EModule::Park,Wheel,MeridianHabitat::DeckFrame(0,1.2));
    Board(Station,P,{97.,4.9,2.6},-90,TEXT("GLASS GARDEN\nREADING  /  CROSSLINE  >"),15,Mint);
    auto* M=Mount(EModule::Market,Wheel,MeridianHabitat::DeckFrame(0,183.));
    // Each landmark shares its physical module's datum with the signs,
    // equipment and lamps. Keep it in a single local frame as the wheel turns.
    auto InstallLandmark=[&](USceneComponent* Parent,const TCHAR* Name,double X=0.,const TCHAR* Kit=TEXT("Blocks")) {
        const FString Path=FString::Printf(TEXT("/Game/Survey/OrbitalStation/City/%s/SM_%s"),Kit,Name);
        auto* Interior=NewObject<UHabitatLandmarkMesh>(Station);
        Landmarks.Add(Interior);
        Interior->SetupAttachment(Parent);Interior->SetMobility(EComponentMobility::Movable);
        Interior->SetRelativeLocation(FVector(X*100.,0,0));
        Interior->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        Interior->SetCanEverAffectNavigation(false);Interior->SetCullDistance(48000.f);
        Interior->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Interior->SetCollisionResponseToAllChannels(ECR_Block);
        Interior->RegisterComponent();
        return Interior;
    };
    InstallLandmark(P,TEXT("GlassGarden"));
    InstallLandmark(M,TEXT("KilnMarket"));
    const TCHAR* Trades[]={TEXT("01   /   GOODS IN"),TEXT("02   /   SORTING"),TEXT("03   /   MINERAL EXCHANGE"),
        TEXT("04   /   SEAL REPAIR"),TEXT("05   /   KILN KITCHEN"),TEXT("06   /   TERRACE CAFE")};
    const double DoorsY[]={-33.,-21.5,-10.,1.5,13.,23.16};
    for(int I=0;I<6;++I)
        Board(Station,M,{(I<2?91.47:I<4?91.05:91.73)+.427,DoorsY[I]+.46,3.67},0,Trades[I],16,I/2==1?Mint:Amber);
    Board(Station,M,{94.15,-26.8,3.50},-90,TEXT("KILN MARKET\nFREIGHT    /    FOOD    /    KEEL YARD  ^"),19,Amber,
        TEXT("KILN MARKET\nCROSSLINE B  /  GLASS GARDEN  ^"));
    auto* Y=Mount(EModule::Yard,Wheel,YardFrame());
    Board(Station,Y,{111.,0.,3.15},180,TEXT("KEEL YARD   /   PUBLIC GALLERY\n<  PANORAMA        FINAL JOIN  >"),18,White);
    Board(Station,Y,{175.,1.75,2.9},0,TEXT("RETURN   /   KILN MARKET  <\nCROSSLINE TO GLASS GARDEN"),16,Mint);
    const TCHAR* Roles[]={TEXT("01   STOCK\nALLOY / PLATE"),TEXT("02   SECTIONS\nPRESSURE FRAMES"),TEXT("03   FINAL JOIN\nLIFT TABLE 04"),TEXT("04   DEPARTURE\nOUTBOUND  >")};
    const double ExhibitX[]={120.,132.,150.,168.};
    for(int I=0;I<4;++I)Board(Station,Y,{ExhibitX[I],-2.06,1.52},90,Roles[I],12,White);
    Board(Station,Y,{110.63,-18.3,1.73},0,TEXT("MYS-04  /  INTERSTELLAR TRANSPORT\nFRAME 06-09   /   OPEN FOR INSTALLATION"),11,Mint);
    Board(Station,Y,{179.78,12.0,1.73},180,TEXT("<   RETURN   /   KILN MARKET"),13,Amber);
    auto* Ship=Mount(EModule::Hull,Wheel,FTransform(FVector(203.,2.,3.)*100.)*YardFrame());
    for(double Yd:{-43.,-9.,18.,43.}){
        auto* Flood=Practical(Station,Ship,{-17.,Yd,18.},5600,55,{.83,.93,1.},5.5);
        Flood->SetRelativeRotation(FVector(1.,.07,-.68).Rotation());
        auto* Fill=Practical(Station,Ship,{-23.,Yd,-1.5},2500,45,{1.,.81,.57},4.4);
        Fill->SetRelativeRotation(FVector(1.,0,.48).Rotation());
    }
    Hoist=Mount(EModule::Hoist,Ship,FTransform(FVector(-10.,10.,20.2)*100.));
    Hoist->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    for(double X:ExhibitX)Practical(Station,Y,{X,0,4.24},300,15,{.83,.94,.95},2.8);
    Guideway=Mount(EModule::Guideway,Wheel,FTransform::Identity);
    Car=Mount(EModule::Train,Wheel,RailFrame(0));
    InstallRailDisplays(Car, 0);
    Board(Station,Car,{-2.04,2.51,2.67},0,TEXT("EXIT  /  PLATFORM"),12,Mint);
    Practical(Station,Car,{0,0,2.88},240,9,{.86,.97,1.});
    for(const auto& F:LivingLights) {
        auto* Parent=F.Site==EModule::Court?C:F.Site==EModule::Park?P:M;
        const FLinearColor Tint=F.Kind==ELight::Garden?FLinearColor(.81,.95,.82):
            F.Kind==ELight::Stall?FLinearColor(1.,.76,.49):FLinearColor(1.,.84,.61);
        auto* L=Practical(Station,Parent,F.At-FVector(0,0,.04),F.Lumens,F.Radius,Tint,F.Width);
        L->ComponentTags.Add(TEXT("LivingFixture"));L->SetSpecularScale(.035f);
        L->SetCastShadows(F.Kind==ELight::Stall || F.Lumens>=490.f);
        L->MaxDrawDistance=(F.Radius+37.f)*100.f;L->MaxDistanceFadeRange=1000.f;
        if(F.Kind==ELight::Stall)ShopLights.Add(L);
    }
    Equipment.Add(Loop(Station,P,{95,7.6,1.2},TEXT("GardenAir"),18));
    Equipment.Add(Loop(Station,Car,{.1,-2.,.3},TEXT("CrosslineMotor"),38));
    Equipment.Add(Loop(Station,M,{87.,13.,1.},TEXT("KilnService"),34));
    Equipment.Add(Loop(Station,Y,{179.,8.,6.},TEXT("YardHoist"),90));
    BuildDistricts(Wheel);
    BuildGinkgo(Wheel);
    BuildLocal(Wheel);
    BuildPassengerHalls(Wheel);
    BuildPortHalls(H,C,Y,Ship);
    BuildPromenades(P,M);
    LocalMotor=Loop(Station,LocalCars,{GinkgoStreet::LocalRailX,3.,.33},TEXT("CrosslineMotor"),52);
    for(int Bank=0;Bank<3;++Bank) {
        auto* Parent=Bank==0?Car.Get():Mount(Bank==1?EModule::GardenPlatform:EModule::Platform,Wheel,RailFrame(Bank-1));
        for(int Side:{-1,1})Doors.Add(Mount(EModule::Leaf,Parent,FTransform::Identity));
        if(Bank) {
            const bool Garden=Bank==1;
            BuildPlatformWing(Parent,Garden);
            auto* Lobby=InstallLandmark(Parent,Garden?TEXT("ReadingHall"):TEXT("BaggageHall"),-RailX);
            const auto Name=Garden?TEXT("A    /    GARDEN READING HALL"):TEXT("B    /    BAGGAGE EXCHANGE");
            for(double X:{48.6,76.7}) {
                Board(Station,Lobby,{X-.324,0,4.12},180,TEXT("CROSSLINE   >   PLATFORM"),32,White);
                Board(Station,Lobby,{X+.324,0,4.12},0,Name,32,Garden?Mint:Amber);
            }
            if(!Garden)for(double Side:{-1.,1.}) {
                Board(Station,Lobby,{58.24,Side*3.43,3.69},-Side*90.,Side<0?TEXT("01  /  BAG DROP"):TEXT("02  /  BAG DROP"),18,Amber);
                Board(Station,Lobby,{48.95,Side*3.48,2.91},-Side*90.,TEXT("FABRICATION    B23-S3   /   LAB    B22-N3"),10,Mint);
            }
            for(double Yd:{-7.8,7.8})for(double X:{55.,70.})
                Practical(Station,Lobby,{X,Yd,5.54},520.f,14.f,Garden?FLinearColor(.93f,.89f,.74f):FLinearColor(.76f,.91f,1.f),4.9f);
            Board(Station,Parent,{-10.92,0,3.27},180,FString(TEXT("CROSSLINE   /   "))+StopName(Bank),16,Amber);
            Board(Station,Parent,{-6.6,1.79,1.76},-90,TEXT("F   CALL TRAIN"),9,Mint);
            PlatformStatus.Add(Board(Station,Parent,{-3.10,0,2.99},180,{},13,White));
            if(Garden){
                namespace Link=GinkgoExchange;
                auto* Ramp=Mount(EModule::TransferRamp,Wheel,RailFrame(0.));
                Board(Station,Parent,{Link::X,-2.143,2.81},90,TEXT("L01   /   WEST LINE\nGINKGO STREET    ^"),17,Amber,
                    TEXT("<    CROSSLINE  A\nGLASS GARDEN    >"));
                Board(Station,Parent,{-9.49,0,2.85},0,TEXT("L01   /   GINKGO    >"),15,Amber);
                for(double Yd:{Link::Bend().Y,-24.,-18.,-12.,-6.})
                    Practical(Station,Ramp,{Link::X,Yd,Link::Floor(Yd)+2.96},125.f,8.f,{1.f,.9f,.72f},1.8f);
                Board(Station,Ramp,{Link::X+1.52,Link::Bend().Y,Link::Bend().Z+1.81},180,
                    TEXT("CROSSLINE  A    >\nB   /   KILN MARKET"),17,Mint);
                Board(Station,Ramp,{Link::X,Link::Bend().Y-1.51,Link::Bend().Z+1.81},90,
                    TEXT("<    GINKGO STREET\nL01   /   WEST LINE"),17,Amber);
                auto* Gate=InstallLandmark(Parent,TEXT("GinkgoGardenGate"),-RailX,TEXT("Ginkgo"));
                Practical(Station,Gate,{GinkgoStreet::GardenX+.625,0,3.243},165,5.8,{1.,.819,.536},1.84f);
            }else Board(Station,Parent,{-10.75,-1.77,2.35},0,TEXT("<   KILN MARKET\n<   KEEL YARD"),13,Mint);
            Practical(Station,Parent,{-6.7,0,3.48},245,13,{1.,.82,.58});
        }
    }
    PlaceDoors();UpdateBoards();
}
FTransform UStationCity::TrainFrame() const {return Car->GetComponentTransform();}
void UStationCity::PlaceDoors()
{
    Car->SetRelativeTransform(RailFrame(Fraction));
    for(int I=0;I<Doors.Num();++I) {
        const int Bank=I/2;
        const double Gap=(Bank==0||Bank==At)?FMath::SmoothStep(0.,1.,Opening)*1.41:0.;
        Doors[I]->SetRelativeLocation(FVector(Bank==0?-2.12:-2.30,(I%2?1.:-1.)*(.70+Gap),0)*100.);
    }
}
void UStationCity::UpdateBoards()
{
    for(int Stop:{1,2})if(PlatformStatus.IsValidIndex(Stop-1)) {
        const FString Status=OpenAt(Stop)?TEXT("BOARD NOW"):Phase==ERailPhase::Running?TEXT("IN SERVICE"):TEXT("CALL / WAIT");
        PlatformStatus[Stop-1]->SetText(FText::FromString(FString::Printf(TEXT("%s   >   %s\n%s"),StopName(Stop),StopName(3-Stop),*Status)));
    }
}
double UStationCity::CrosslineSpeed() const
{
    if(Phase!=ERailPhase::Running)return 0.;
    // Derivative of the fifth-order distance curve in metres per second.
    const double U=Ride*(1.-Ride);
    return MeridianHabitat::FloorRadius*UE_DOUBLE_PI*30.*U*U/RideSeconds;
}

// Signed acceleration along the coach +Y axis (m/s^2). Differentiate the
// same station-to-station distance curves used by both train controllers.
double UStationCity::LongitudinalAcceleration(bool West) const
{
    if(!West) {
        if(Phase!=ERailPhase::Running)return 0.;
        return (At==1?1.:-1.)*MeridianHabitat::FloorRadius*UE_DOUBLE_PI*
            60.*Ride*(1.-Ride)*(1.-2.*Ride)/(RideSeconds*RideSeconds);
    }
    const auto& Line=WestLine;
    if(Line.Phase!=ERailPhase::Running)return 0.;
    const double T=Line.Duration(), RampSeconds=FGinkgoLine::Ramp;
    const double U=FMath::Clamp(FMath::Min(Line.Elapsed,T-Line.Elapsed)/RampSeconds,0.,1.);
    const double Speed=(Line.To-Line.At)*GinkgoStreet::TrackRadius*FMath::DegreesToRadians(GinkgoStreet::AngleStep)/(T-RampSeconds);
    return Speed*6.*U*(1.-U)/RampSeconds*(Line.Elapsed<T*.5?1.:-1.);
}

int UStationCity::CrosslineSeconds() const
{
    if (Phase == ERailPhase::Open) return FMath::CeilToInt(DwellSeconds - Time);
    if (Phase == ERailPhase::Running) return FMath::CeilToInt((1. - Ride) * RideSeconds);
    return 0;
}

FString UStationCity::CrosslineInfo(int Stop) const
{
    const int Next=Destination();
    const int ETA=CrosslineSeconds();
    if(Stop) {
        if(OpenAt(Stop))return FString::Printf(TEXT("Board for %s    /    Doors close in %d s"),
            StopName(3-At),ETA);
        if(Next!=Stop)return ReturnRequested?TEXT("Return requested    /    Wait behind the line"):
            Phase==ERailPhase::Closing?TEXT("F    Reopen doors"):TEXT("F    Call Crossline");
        if(Phase==ERailPhase::Running)return FString::Printf(TEXT("Arriving in %d s    /    Stand clear"),ETA);
        return Phase==ERailPhase::Closing?TEXT("On its way    /    Wait behind the line"):TEXT("Doors opening");
    }
    if(Phase==ERailPhase::Running)return FString::Printf(TEXT("%s    /    %d s    /    %.0f km/h"),
        StopName(Next),ETA,CrosslineSpeed()*3.6);
    if(Phase==ERailPhase::Open)return FString::Printf(TEXT("%s    /    F  Depart for %s    /    %d s"),
        StopName(At),StopName(3-At),ETA);
    return FString(Phase==ERailPhase::Closing?TEXT("Closing    >    "):TEXT("Opening    /    "))+StopName(Next);
}

void UStationCity::Call(int Stop)
{
    if(Stop<1||Stop>2)return;
    if(Phase==ERailPhase::Running) {
        if(Stop==At)ReturnRequested=true;
        return;
    }
    if(Stop!=At) {
        if(Phase==ERailPhase::Opening)ReturnRequested=true;
        else if(Phase==ERailPhase::Open)Depart();
        return;
    }
    Time=0.;ReturnRequested=false;
    if(Phase==ERailPhase::Closing){Phase=ERailPhase::Opening;UpdateBoards();}
}
void UStationCity::Depart()
{
    if(Phase==ERailPhase::Open){Phase=ERailPhase::Closing;Time=0.;Ride=0.;UpdateBoards();}
}

void UStationCity::AdvanceCrossline(double Seconds,bool Blocked)
{
    // Check before moving a leaf, including the tick dwell expires. Keep the
    // aperture when reversing, so even a partial closure can be interrupted.
    if(Phase==ERailPhase::Open) {
        if(Blocked){Time=0.;return;}
        Time+=Seconds;
        if(Time<DwellSeconds)return;
        Seconds=Time-DwellSeconds;
        Depart();
    }
    if(Phase==ERailPhase::Closing && Blocked)Phase=ERailPhase::Opening;
    if(Phase==ERailPhase::Closing) {
        const double Left=Opening*GateSeconds;
        if(Seconds<Left){Opening-=Seconds/GateSeconds;return;}
        Seconds-=Left;Opening=0.;Ride=0.;Phase=ERailPhase::Running;
    }
    if(Phase==ERailPhase::Running) {
        const double Left=(1.-Ride)*RideSeconds;
        if(Seconds<Left) {
            Ride+=Seconds/RideSeconds;
            // Stationary velocity and acceleration at both berths.
            const double T=Ride*Ride*Ride*(10.+Ride*(6.*Ride-15.));
            Fraction=At==1?T:1.-T;
            return;
        }
        Seconds-=Left;At=3-At;Fraction=At-1.;Ride=1.;Phase=ERailPhase::Opening;
    }
    if(Phase==ERailPhase::Opening) {
        Opening=FMath::Min(1.,Opening+Seconds/GateSeconds);
        if(Opening<1.)return;
        // Guarantee one full, usable stop even after a long loading frame.
        Phase=ERailPhase::Open;Time=ReturnRequested?DwellSeconds-14.:0.;ReturnRequested=false;
    }
}
void UStationCity::Advance(double Dt)
{
    if(!Ready())return;
    AdvanceLocal(Dt);
    HoistTime=FMath::Fmod(HoistTime+Dt,52.);
    Hoist->SetRelativeLocation(FVector(-8.3-4.2*FMath::Cos(HoistTime*(2.*UE_DOUBLE_PI/52.)),10.,20.2)*100.);
    ChartDelay-=Dt;if(ChartDelay<=0.){ChartDelay=.45;UpdateAtlas();}
    const auto Previous=Phase;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const APawn* P=PC?PC->GetPawn():nullptr;
    // Before the wheel rotates, pawn and doors still share last tick's pose.
    const bool Blocked=P && InCrosslineDoor(TrainFrame().InverseTransformPosition(P->GetActorLocation())*.01);
    AdvanceCrossline(Dt,Blocked);
    if(Previous!=ERailPhase::Open || Phase!=Previous)PlaceDoors();
    if(Phase!=Previous)UpdateBoards();
    UpdateFacilities();
}
void UStationCity::UpdateFacilities()
{
    const auto Shift=Station->Residence->Shift();
    if(PreviousShift!=int(Shift)) {
        int Index=0;
        const float Gain=StationLife::Serving(Shift)?1.f:Shift==StationLife::EShift::Cleaning?1.13f:
            Shift==StationLife::EShift::Quiet?.40f:.69f;
        for(const auto& F:LivingLights)if(F.Kind==ELight::Stall)
            ShopLights[Index++]->SetIntensity(F.Lumens*Gain);
        PreviousShift=int(Shift);
    }
    auto* PC=GetWorld()->GetFirstPlayerController();if(!PC || !PC->GetPawn())return;
    const FVector Listener=PC->GetPawn()->GetActorLocation();
    for(int I=0;I<Equipment.Num();++I) {
        auto* A=Equipment[I].Get();const bool Near=FVector::DistSquared(Listener,A->GetComponentLocation())<FMath::Square(I==3?13000.:6000.);
        if(!Near){if(A->IsPlaying())A->Stop();continue;}
        const float Motor=float(CrosslineSpeed()/(MeridianHabitat::FloorRadius*UE_DOUBLE_PI*1.875/RideSeconds));
        const float Level=I==0?.34f:I==1?.12f+.62f*Motor:I==2?(StationLife::Serving(Shift)?.64f:.23f):.68f;
        A->SetVolumeMultiplier(Level);
        if(I==1)A->SetPitchMultiplier(.68f+Motor*.72f);
        if(A->Sound && !A->IsPlaying())A->Play(FMath::Fmod(GetWorld()->GetTimeSeconds(),7.98f));
    }
}
void UStationCity::RestoreTrain(FName Id)
{
    BuildCity();
    At=Id==StopId(2)?2:1;Fraction=double(At-1);Opening=1.;Time=Ride=0.;ReturnRequested=false;
    Phase=ERailPhase::Open;PlaceDoors();UpdateBoards();
}

void UStationCity::InstallAtlas(USceneComponent* Hall)
{
    Chart=Hall;
    const FColor Ice(155,232,226),Honey(255,199,116);
    auto Dots=[this,Hall](UMaterialInterface* Material) {
        auto* C=NewObject<UInstancedStaticMeshComponent>(Station);C->SetupAttachment(Hall);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere")));
        C->SetMaterial(0,Material);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);
        C->SetCanEverAffectNavigation(false);C->SetCullDistance(18000.);C->RegisterComponent();return C;
    };
    Worlds=Dots(Station->RotorMesh()->GetMaterial(2));
    Beacons=Dots(Station->RotorMesh()->GetMaterial(7));
    Conics=NewObject<UProceduralMeshComponent>(Station);Conics->SetupAttachment(Hall);
    Conics->SetMaterial(0,Station->RotorMesh()->GetMaterial(2));Conics->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Conics->SetCastShadow(false);Conics->SetCullDistance(15000.);Conics->RegisterComponent();
    ChartLegend=Board(Station,Hall,{30.68,6.,1.58},180,TEXT("SYSTEM EPHEMERIS"),10,Ice);
    Board(Station,Hall,{34.48,6.,4.42},180,TEXT("MERIDIAN  /  SYSTEM EPHEMERIS"),17,Honey);
    Board(Station,Hall,{30.62,6.,.72},180,TEXT("F   NEXT BODY   /   LIVE RANGE FROM MERIDIAN"),6.7,Ice);
    Board(Station,Hall,{23.31,-4.35,2.87},180,TEXT("MERIDIAN STATION    /    PUBLIC ROUTES"),13,Honey);
    const TCHAR* Labels[]={TEXT("DOCK\n01"),TEXT("CENTRAL\nSTATION"),TEXT("LANTERN\nCOURT"),TEXT("GLASS\nGARDEN"),TEXT("CROSS-\nLINE"),TEXT("KILN\nMARKET"),TEXT("KEEL\nYARD")};
    for(int I=0;I<7;++I)Board(Station,Hall,{23.30,-6.84+I*.82,I%2?1.30:2.09},180,Labels[I],6.4,Ice);
    Board(Station,Hall,{23.30,-4.35,.87},180,TEXT("YOU ARE HERE  /  CENTRAL     |     LIFT 01     |     TRAIN A <> B"),6.4,Honey);
    Board(Station,Hall,{16.5,-1.8,2.7},180,TEXT("<  LIFT 01 / A + B     |     STATION PLAN  >"),12,Honey);
}
void UStationCity::UpdateAtlas()
{
    if(!Chart)return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!Pilot)return;
    const FVector Observer=Chart->GetComponentTransform().InverseTransformPosition(Pilot->GetActorLocation())*.01;
    if(AtlasCount && FVector::DistSquared(Observer,{34.5,6,1.5})>FMath::Square(160.))return;
    if(!System){TActorIterator<ASurveyOrbitSystem> It(GetWorld());if(It)System=*It;}
    if(!System || System->Meridian()==INDEX_NONE)return;
    const auto& Bodies=System->Orbits();const double Now=System->Seconds();
    const FVector Star=System->StarPosition(Now);
    const FVector Home=System->Position(System->Meridian(),Now),North=System->North();
    const FVector X=FVector::VectorPlaneProject(FVector::XAxisVector,North).GetSafeNormal(UE_SMALL_NUMBER,FVector::YAxisVector);
    const FVector Y=North^X;
    auto Plot=[&](FVector V,double Radius,FVector Centre){
        const FVector D=V.GetSafeNormal();
        // Tip the table toward arrivals while preserving orbit bearings.
        return Centre+FVector(D.Dot(X)*Radius*.68,D.Dot(Y)*Radius,D.Dot(X)*Radius*.50+D.Dot(North)*Radius*.60);
    };
    auto Dot=[](UInstancedStaticMeshComponent* G,int Slot,FVector M,double DiameterM){
        const FTransform T(FQuat::Identity,M*100.,FVector(DiameterM));
        if(Slot<G->GetInstanceCount())G->UpdateInstanceTransform(Slot,T,false,false,true);else G->AddInstance(T);
    };
    double Outer=1.;TArray<int,TInlineAllocator<24>> Planets;
    for(int I=0;I<Bodies.Num();++I)if(Bodies[I].Kind==EAtlasBody::Planet){
        Planets.Add(I);Outer=FMath::Max(Outer,(System->Position(I,Now)-Star).Size()*.00001);
    }
    if(!Planets.Num())return;
    const FVector Centre(34.5,6.,2.44);
    auto PlanetPoint=[&](FVector V) {
        const double R=2.70*FMath::Loge(1.+V.Size()*.00001/250000.)/FMath::Loge(1.+Outer/250000.);
        return Plot(V,R,Centre);
    };
    if(!Conics->GetNumSections()) {
        TArray<FVector> Points;TArray<int32> Ids;
        for(int Body:Planets)if(Bodies[Body].Rate>0.) {
            const double Period=2.*UE_DOUBLE_PI/Bodies[Body].Rate;
            for(int Segment=0;Segment<72;++Segment) {
                const double T1=Now+Period*Segment/72.,T2=T1+Period*.82/72.;
                const FVector A=PlanetPoint(System->Position(Body,T1)-System->StarPosition(T1));
                const FVector B=PlanetPoint(System->Position(Body,T2)-System->StarPosition(T2));
                const FVector Wing=((B-A)^FVector(-.50,0,.68)).GetSafeNormal()*(Body==System->Meridian()?.012:.007);
                const int K=Points.Num();for(FVector P:{A-Wing,A+Wing,B+Wing,B-Wing})Points.Add(P*100.);
                Ids.Append({K,K+1,K+2,K,K+2,K+3,K+2,K+1,K,K+3,K+2,K});
            }
        }
        Conics->CreateMeshSection_LinearColor(0,Points,Ids,{}, {},{}, {},false);
    }
    Dot(Beacons,0,Centre,.34);
    for(int I=0;I<Planets.Num();++I) {
        const int Body=Planets[I];const FVector V=System->Position(Body,Now)-Star;
        Dot(Worlds,I,PlanetPoint(V),Body==System->Meridian()?.26:.16);
    }
    Worlds->MarkRenderStateDirty();AtlasCount=Planets.Num();
    TArray<int> Signals;Pilot->NavigationSignals(Signals);
    FString Local;
    // A separate planet-centred inset resolves Q1, Q2 and the relay that
    // would coincide with Meridian at stellar scale.
    int Count=1;
    for(int Id:Signals)if(Id==ASurveyPawn::CityBeacon || ASurveyPawn::IsOrbitalBeacon(Id)) {
        const FVector Offset=Pilot->BeaconPosition(Id)-Home;
        const double R=.86*FMath::Clamp(Offset.Size()/4.e7,.15,1.3);
        Dot(Beacons,Count++,Plot(Offset,R,{32.41,7.45,2.12}),.085);
        if(!Local.IsEmpty())Local+=TEXT("  /  ");
        Local+=Pilot->TargetLabel(Id).Left(2);
    }
    while(Beacons->GetInstanceCount()>Count)Beacons->RemoveInstance(Beacons->GetInstanceCount()-1);
    Beacons->MarkRenderStateDirty();SignalCount=Count-1;
    const int Selected=Planets[SelectedBody%Planets.Num()];
    const double Km=FVector::Distance(Home,System->Position(Selected,Now))*.00001;
    ChartLegend->SetText(FText::FromString(FString::Printf(TEXT("YOU ARE HERE   /   %s\n%s     %.0f km\nLOCAL SIGNALS   /   %s"),
        *Bodies[System->Meridian()].Name,*Bodies[Selected].Name,Km,*Local)));
}
bool UStationCity::InspectAtlas(FVector WorldEye,FVector Look)
{
    if(!Chart || !AtlasCount)return false;
    const FVector To=Chart->GetComponentTransform().TransformPosition(FVector(30.64,6.,1.45)*100.)-WorldEye;
    if(To.SizeSquared()>FMath::Square(265.) || To.GetSafeNormal().Dot(Look)<.60)return false;
    SelectedBody=(SelectedBody+1)%AtlasCount;UpdateAtlas();return true;
}

void UStationCity::BuildLocal(USceneComponent* Wheel)
{
    using namespace GinkgoStreet;
    auto Root=[&](const FTransform& T) {
        auto* Node=NewObject<USceneComponent>(Station);
        Node->SetupAttachment(Wheel);Node->SetRelativeTransform(T);Node->RegisterComponent();return Node;
    };
    auto Asset=[](const TCHAR* Name) {
        return LoadObject<UStaticMesh>(nullptr,*(FString(TEXT("/Game/Survey/OrbitalStation/City/Ginkgo/SM_Ginkgo"))+Name));
    };
    auto Piece=[&](USceneComponent* Parent,const TCHAR* Name,FVector M=FVector::ZeroVector) {
        auto* C=NewObject<UStaticMeshComponent>(Station);C->SetupAttachment(Parent);
        C->SetMobility(EComponentMobility::Movable);C->SetRelativeLocation(M*100.);
        C->SetStaticMesh(Asset(Name));C->SetLightingChannels(false,false,true);
        C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);C->SetCollisionResponseToAllChannels(ECR_Block);
        C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCullDistance(17000.);
        C->RegisterComponent();return C;
    };
    auto Lamp=[&](USceneComponent* Parent,FVector M,FLinearColor Hue,float Power=72.f,float Radius=8.f,float Width=3.f) {
        auto* L=Practical(Station,Parent,M,Power,Radius,Hue,Width);
        L->SetLightingChannels(false,false,true);L->MaxDrawDistance=8500.;L->MaxDistanceFadeRange=1600.;
    };
    auto Leaves=[&](USceneComponent* Parent,bool Train) {
        for(int I=0;I<8;++I)LocalLeaves.Add(Piece(Parent,TEXT("Shutter"),{Train?15.958:15.642,0.,Train?.183:0.}));
    };
    const FColor Gold(255,211,133),Ice(211,249,238);
    const FLinearColor Warm(1.f,.876f,.682f);
    const FColor Colors[]={Gold,{136,208,255},{216,245,146},{137,249,227},{221,194,255}};
    const TCHAR* const Streets[]={TEXT("HOMES"),TEXT("STAR GALLERY"),TEXT("CITRUS COURT"),TEXT("WATER GARDEN"),TEXT("READING BAY")};
    static_assert(UE_ARRAY_COUNT(Streets)==Stops && UE_ARRAY_COUNT(Colors)==Stops);
    const TCHAR* Keys=TEXT("1  GINKGO     2  TRANSIT     3  ORCHARD     4  TIDAL     5  STILLWATER");
    LocalCars=Root(WestLine.Pose());
    Leaves(LocalCars,true);
    for(int I=0;I<Stops;++I) {
        auto* Base=Root(FTransform(FVector(0.,0.,-100.*ServiceDrop))*GinkgoStreet::Frame(I));
        Mount(EModule::WestSills,Base,FTransform::Identity);
        if(I)Piece(Base,TEXT("Wayside"));
        BuildPlatformPlanting(Base,I);
        if(I==Stops-1)Piece(Base,TEXT("EndStop"));
        Piece(Base,TEXT("Screen"));Leaves(Base,false);
        const FString Name=FString::Printf(TEXT("L%02d    /    %s"),I+1,GinkgoStreet::StopName(I));
        const auto Tint=Colors[I];
        for(double Y:{CommonsY,SecondCarY-DoorOffset})
            LocalBoards.Add(Board(Station,Base,{15.49,Y,2.901},180,TEXT("WEST LINE    /    SELECT YOUR STOP"),11.f,Ice));
        if(!I) {
            Board(Station,Base,{8.816,3.35,1.908},0,Keys,12.f,Gold);
            for(int Bay=0;Bay<LinkBays;++Bay) {
                const double X=LinkStart+(Bay+.5)*BayLength;
                Piece(Base,TEXT("Exchange"),{X,CrossingY,0})->SetCullDistance(24000.);
                for(int J:{-1,0,1})
                    Lamp(Base,{X+J*BayLength/3.,CrossingY,2.995},(Bay/2)%2?FLinearColor(.76f,.92f,1.f):Warm,170.f,9.f,2.1f);
                const auto East=FString::Printf(TEXT("A   /   CROSSLINE   %d m   ^"),FMath::RoundToInt(LinkEnd-X+32.));
                const auto West=FString::Printf(TEXT("L01   /   GINKGO   %d m   ^"),FMath::RoundToInt(X-3.));
                Board(Station,Base,{X-.05,CrossingY,2.773},180,East,13.f,Ice,*West);
            }
            Board(Station,Base,{22.861,CrossingY,3.158},180,TEXT("CROSSLINE  A    /    TO  B    ^"),13.f,Ice,
                TEXT("L01    ^   /   STREET    >"));
            Board(Station,Base,{22.147,CrossingY-1.58,2.767},-90,TEXT("<    A + B    /    WEST LINE    >"),11.f,Gold);
            Board(Station,Base,{12.459,CrossingY-1.55,2.71},90,TEXT("CROSSLINE  A    /    STREET    >"),13.f,Ice);
            continue;
        }
        const FLinearColor Hue=FLinearColor::FromSRGBColor(Tint)*.64f+Warm*.36f;
        for(double Y:{-25.2,-16.8,-8.4,0.,8.4,16.8,25.2}) {
            Lamp(Base,{13.21,Y,3.32},Warm,93.,8.86,3.74);
            if(Y> -21.)Lamp(Base,{9.307,Y,3.21},Hue,77.,7.54,2.69);
        }
        for(double Y:{-9.58,-1.72,8.58,16.44}) {
            Board(Station,Base,{8.619,Y,1.96},0,Name,24.f,Tint);
            Board(Station,Base,{8.62,Y,1.499},0,FString::Printf(TEXT("A%02d WEST    /    %s"),22+I*BayStep,Streets[I]),12.f,Ice);
        }
        for(double Y:{-14.35,2.981,14.927}) {
            Board(Station,Base,{12.03,Y+.104,2.927},90,TEXT("EXIT    /    ")+Name+TEXT("    ^"),8.95f,Tint);
            Board(Station,Base,{12.03,Y-.104,2.927},-90,TEXT("LOCAL    /    PLATFORM    ^"),8.95f,Ice);
        }
        Board(Station,Base,{9.032,-25.2,7.055},0,Name,23.f,Tint,TEXT("1 - 5    /    WEST LINE"));
        Board(Station,Base,{4.584,-25.2,7.045},180,TEXT("WEST LINE    /    TRAINS"),21.f,Gold);
        Board(Station,Base,{7.346,-19.864,7.87},90,Name+TEXT("    /    WEST LINE"),25.f,Tint);
        Board(Station,Base,{7.346,-28.627,7.87},-90,Name+TEXT("    /    WEST LINE"),25.f,Tint);
        Board(Station,Base,{11.72,-25.2,3.061},0,TEXT("EXIT   ^   ")+Name,14.f,Tint,TEXT("WEST LINE   /   PLATFORM   >"));
        Lamp(Base,{7.,-25.16,7.39},Warm,248.f,9.6f,3.62f);
        Lamp(Base,{11.,-25.16,3.293},Hue,71.f,6.8f,1.68f);
    }
    for(double Y:{FirstCarY,SecondCarY}) {
        Piece(LocalCars,TEXT("Coach"),{LocalRailX,Y,0.});
        InstallRailDisplays(LocalCars, Y == FirstCarY ? 1 : 2);
        for(double D:{-DoorOffset,DoorOffset}) {
            Lamp(LocalCars,{LocalRailX,Y+D,2.412},Warm,51.f,5.56f,1.66f);
            Board(Station,LocalCars,{LocalRailX-1.684,Y+D,2.529},180,
                Y==FirstCarY?TEXT("01    /    WEST LINE"):TEXT("02    /    WEST LINE"),9.f,Gold);
        }
        Lamp(LocalCars,{LocalRailX,Y,2.426},Warm,29.f,4.32f,1.62f);
    }
    // Overlapping chord ends close the bore. The rigid pair follows a smooth
    // circular datum, independent of mesh tessellation and of the wheel spin.
    auto* Bore=NewObject<UInstancedStaticMeshComponent>(Station);Bore->SetupAttachment(Wheel);
    Bore->SetStaticMesh(Asset(TEXT("Bore")));Bore->SetLightingChannels(false,false,true);
    Bore->SetCollisionEnabled(ECollisionEnabled::NoCollision);Bore->SetCanEverAffectNavigation(false);
    Bore->SetCullDistances(11000,16400);Bore->SetCastShadow(false);Bore->RegisterComponent();
    const double Edge=FMath::Atan2(29.33,TrackRadius);
    const double Step=FMath::DegreesToRadians(AngleStep);
    constexpr int Sections=38;
    const double Arc=(Step-2.*Edge)/Sections;
    for(int I=0;I<Stops-1;++I)for(int J=0;J<Sections;++J) {
        const double Theta=Step*I+Edge+Arc*(J+.5);
        const FTransform Section(FQuat::Identity,FVector(LocalRailX,0.,-ServiceDrop-.058)*100.,
            FVector(1.,TrackRadius*Arc/12.,1.));
        Bore->AddInstance(Section*GinkgoStreet::Frame()*FTransform(FQuat(FVector::XAxisVector,Theta)));
    }
    PlaceLocal();AdvanceLocal(0.);
}
