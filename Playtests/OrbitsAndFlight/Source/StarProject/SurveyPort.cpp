#include "SurveyPort.h"
#include "FieldworkDepth.h"
#include "CivilArchitecture.h"
#include "SurveyArt.h"
#include "ServiceMediumComponent.h"
#include "DistrictSound.h"
#include "Components/AudioComponent.h"
#include "SurveyTerrain.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
enum ELayer { Concrete,Glass,Alloy,Bronze,Asphalt,IceLight,AmberLight,Paint,Drum,Mast,Shell,Dome,BlockDeck,LayerCount };
const TCHAR* const Names[]={TEXT("Concrete"),TEXT("Glass"),TEXT("Alloy"),TEXT("Bronze"),TEXT("Asphalt"),TEXT("IceLight"),TEXT("AmberLight"),TEXT("Paint"),TEXT("Drum"),TEXT("Mast"),TEXT("Shell"),TEXT("Dome"),TEXT("BlockDeck")};
const TCHAR* const Materials[]={TEXT("Concrete"),TEXT("Glass"),TEXT("Alloy"),TEXT("Bronze"),TEXT("Asphalt"),TEXT("IceLight"),TEXT("AmberLight"),TEXT("Paint"),TEXT("Glass"),TEXT("Alloy"),TEXT("Shell"),TEXT("Canopy"),TEXT("Plaza")};
// East, north and elevation are in metres in the airport tangent frame.
double Ground(double East,double North)
{
    const FVector N=FVector(SurveyTerrain::MeanRadius,East*100.,North*100.).GetSafeNormal();
    return (N.X*SurveyTerrain::GroundRadius(N)-SurveyTerrain::MeanRadius)*.01;
}
}
FVector ASurveyPort::PadPosition(int Index) const
{
    Index=FMath::Clamp(Index,0,18);
    double X=0.,Y=Index==0?0.:(Index==1?-62.:62.),Z=.33;
    if(Index>=3)
    {
        const int I=Index-3,Side=I<8?-1:1;
        const double E=-145.-317.*((I%8)/4),N=Side*202.;
        double G=Ground(E,N);
        for(int A:{-1,1}) for(int B:{-1,1}) G=FMath::Max(G,Ground(E+A*142.,N+B*101.));
        X=E+((I%4)<2?-69.:69.); Y=N+((I%2)==0?-58.:58.); Z=G+1.4;
    }
    return GetActorTransform().TransformPosition(FVector(X,Y,Z)*100.);
}
FVector ASurveyPort::RailPoint(int Index)
{
    const double T=double(Index)/Spans, E=FMath::Lerp(AirportStation,CityStation,T);
    const double N=MeridianLayout::RailNorthM(E);
    const double Lift=18.*FMath::SmoothStep(0.,550.,FMath::Min(E-AirportStation,CityStation-E));
    return FVector(E,N,Ground(E,N)+.55+Lift);
}
ASurveyPort::ASurveyPort()
{
    PrimaryActorTick.bCanEverTick=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PortOrigin")));
    RootComponent->SetMobility(EComponentMobility::Static);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
    for(int I=0;I<LayerCount;++I)
    {
        auto* L=CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Names[I]);
        L->SetupAttachment(RootComponent);
        L->SetStaticMesh(I==Dome?Sphere.Object:(I==Drum || I==Mast)?Cylinder.Object:Box.Object);
        L->SetMobility(EComponentMobility::Static);
        L->SetCollisionProfileName(TEXT("BlockAll"));
        L->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
        if(I==Paint || I==IceLight || I==AmberLight) L->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        L->SetCanEverAffectNavigation(false);
        DistrictGeometry.Add(L);

    }
    Car=CreateDefaultSubobject<USceneComponent>(TEXT("ExpressCar")); Car->SetupAttachment(RootComponent);
    Car->SetMobility(EComponentMobility::Movable);
    auto* Carriage=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PassengerCarriage"));
    Carriage->SetupAttachment(Car);
    Carriage->SetMobility(EComponentMobility::Movable);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ExpressModel(TEXT("/Game/Survey/Transit/MeridianExpress"));
    Carriage->SetStaticMesh(ExpressModel.Object);
    Carriage->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Carriage->SetCanEverAffectNavigation(false);
    // Keep the panoramic and return panes out of the single opaque projection.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CoachOcclusion(TEXT("/Game/Survey/Fieldwork/CoachOccluder"));
    auto* Shade=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PassengerCarShadow"));
    Shade->SetupAttachment(Carriage);
    Shade->SetMobility(EComponentMobility::Movable);
    Shade->SetStaticMesh(CoachOcclusion.Object);
    FieldworkDepth::Configure(*Shade);
    if(CoachOcclusion.Succeeded())Carriage->SetCastShadow(false);
    auto* Coachwork=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ExpressCoachwork"));
    Coachwork->SetupAttachment(Car);
    Coachwork->SetMobility(EComponentMobility::Movable);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Panels(TEXT("/Game/Survey/Transit/ExpressCoachwork"));
    Coachwork->SetStaticMesh(Panels.Object);
    Coachwork->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Coachwork->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rails(TEXT("/Game/Survey/Fieldwork/BodyFrameOccluder"));
    auto* FrameDepth=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoachworkShadow"));
    FrameDepth->SetupAttachment(Coachwork);
    FrameDepth->SetMobility(EComponentMobility::Movable);
    FrameDepth->SetStaticMesh(Rails.Object);
    FieldworkDepth::Configure(*FrameDepth);
    if(Rails.Succeeded())Coachwork->SetCastShadow(false);
    Traction=CreateDefaultSubobject<UAudioComponent>(TEXT("TractionMotor"));
    Traction->SetupAttachment(Car);
    Traction->SetRelativeLocation(FVector(-310.,0.,70.));
    Traction->bAutoActivate=false;
}
void ASurveyPort::BeginPlay()
{
    Super::BeginPlay();
    // The saved scene predates the cadastral survey. Re-evaluate it against the
    // installed terrain without replacing the saved actors or station anchors.
    BuildDistricts();
    FieldworkDepth::Companion(SurveyArt::Attach(*this,TEXT("SettlementArt"),TEXT("MeridianPortTower"),
        FVector(-65.,78.,0.)*100.),TEXT("TowerOccluder"));
    const double ApronCm=GetActorTransform().InverseTransformPosition(PadPosition(0)).Z;
    // The installed, non-blocking service lift has a 395 mm wheel radius
    // under a 400 mm axle. Measure from its actual tread at LOD0.
    if(auto* Lift=SurveyArt::Attach(*this,TEXT("SettlementArt"),TEXT("PortLoadingBridge"),FVector(-800.,2200.,ApronCm-.5)))
        Lift->ComponentTags.Add(TEXT("DeckLevel"));

    SurveyArt::PlaceFieldEquipment(*this,TEXT("CoreTrolley"),FVector(14.,-9.,.34)*100.,-8.f,ApronCm);
    SurveyArt::PlaceFieldEquipment(*this,TEXT("FieldTransit"),FVector(20.,-4.2,.34)*100.,85.f,ApronCm);
    if(auto* Bogies=SurveyArt::PlaceSiteDetail(*this,TEXT("ExpressUnderframe"),FVector::ZeroVector,0.f,false))
    {
        Bogies->SetMobility(EComponentMobility::Movable);
        Bogies->AttachToComponent(Car,FAttachmentTransformRules::KeepRelativeTransform);
        FieldworkDepth::Companion(Bogies,TEXT("TruckOccluder"));
    }
    for(const int Side:{-1,1})
        for(int Bay=0;Bay<12;++Bay)
            SurveyArt::PlaceSiteDetail(*this,TEXT("TerminalFacade"),
                FVector(30.90,Side*62.+(Bay-5.5)*6.,.15)*100.);
    // The station is level. Join both ends to the actual terrain grade so a
    // pedestrian can reach the platform from the street in either direction.
    for(const double CentreX:{AirportStation,CityStation})
    {
        const double Deck=Ground(CentreX,0.)+.25;
        for(int Bay=-4;Bay<=4;++Bay)
            FieldworkDepth::Companion(SurveyArt::PlaceSiteDetail(*this,TEXT("ConcourseBay"),
                FVector(CentreX+Bay*6.,7.26,Deck)*100.),TEXT("ShelterOccluder"));
        for(const int Side:{-1,1})
        {
            const double Start=CentreX+Side*25.6,End=CentreX+Side*34.;
            const FVector A(Start,7.,Deck+.015),B(End,7.,Ground(End,7.)-.035);
            const FQuat Slope=FRotationMatrix::MakeFromXZ(B-A,FVector::ZAxisVector).ToQuat();
            DistrictGeometry[Concrete]->AddInstance(FTransform(Slope,
                ((A+B)*.5-Slope.GetUpVector()*.10)*100.,FVector((B-A).Size(),8.70,.20)));
            for(const double Rail:{-4.22,4.22})
            {
                for(int I=0;I<4;++I)
                {
                    FVector Foot=FMath::Lerp(A,B,I/3.)+FVector(0.,Rail,.47);
                    DistrictGeometry[Alloy]->AddInstance(FTransform(FQuat::Identity,Foot*100.,FVector(.055,.055,.95)));
                }
                for(const double Height:{.54,.95})
                    DistrictGeometry[Alloy]->AddInstance(FTransform(Slope,((A+B)*.5+FVector(0.,Rail,Height))*100.,
                        FVector((B-A).Size()+.05,.055,.055)));
            }
        }
    }
    UServiceMediumComponent::AddGlass(Car,ESurveyBody::Meridian,FVector(97.,136.,230.));
    CivilArchitecture::DressPort(*this,DistrictGeometry,*Car,Ground);
    CivilArchitecture::BuildPromenade(*this,Ground);
    FitObservationCar();
    PositionCar();
    SurveySound::StartDistrictSource(*Traction,ESurveyBody::Meridian);
}
void ASurveyPort::AdvanceService(double Seconds)
{
    if(IsMoving())
    {
        Progress=FMath::Min(1.,Progress+Seconds/TripSeconds);
        PositionCar();
        const float Speed=float(16.*FMath::Square(Progress*(1.-Progress)));
        Traction->SetVolumeMultiplier(.12f+.54f*Speed);
        Traction->SetPitchMultiplier(.80f+.54f*Speed);
    }
}
double ASurveyPort::LineFraction(double P)
{
    return P*P*P*(10.+P*(-15.+6.*P));
}

double ASurveyPort::RestoreLegacyTime(double P)
{
    if(P<=0. || P>=1.) return P;
    constexpr double Ramp=.05;
    const double Travel=(P<Ramp?P*P/(2.*Ramp):P>1.-Ramp?1.-Ramp-FMath::Square(1.-P)/(2.*Ramp):P-Ramp*.5)/(1.-Ramp);
    double Lo=0.,Hi=1.;
    for(int I=0;I<46;++I)
    {
        const double Mid=(Lo+Hi)*.5;
        if(LineFraction(Mid)<Travel) Lo=Mid; else Hi=Mid;
    }
    return (Lo+Hi)*.5;
}

namespace
{
    FVector LineAcceleration(double P,bool CityBound)
    {
        const double Travel=ASurveyPort::LineFraction(P);
        const double Length=ASurveyPort::CityStation-ASurveyPort::AirportStation;
        const double Sign=CityBound?1.:-1.;
        const double E=ASurveyPort::AirportStation+Length*(CityBound?Travel:1.-Travel);
        const double Speed=Sign*Length*30.*FMath::Square(P*(1.-P))/ASurveyPort::TripSeconds;
        const double Acceleration=Sign*Length*60.*P*(1.-P)*(1.-2.*P)/FMath::Square(ASurveyPort::TripSeconds);
        const double North=MeridianLayout::RailNorthM(E);
        const double Before=MeridianLayout::RailNorthM(E-4.),After=MeridianLayout::RailNorthM(E+4.);
        return {Acceleration,(After-Before)/8.*Acceleration+(After-2.*North+Before)/16.*Speed*Speed,0.};
    }
}

FVector ASurveyPort::PassengerAccelerationCmS2(double LocalGravity) const
{
    // A rider in a tilted carriage feels the train's acceleration and the rotation of the local vertical.
    const FVector Down(0.,0.,-LocalGravity);
    const FQuat CarAxes=Car->GetRelativeRotation().Quaternion();
    return Down-CarAxes.UnrotateVector(Down-100.*LineAcceleration(Progress,bCityBound));
}

void ASurveyPort::PositionCar()
{
    const double S=LineFraction(Progress);
    const double Index=(bCityBound?S:1.-S)*Spans;
    const int I=FMath::Min(Spans-1,FMath::FloorToInt(Index));
    const FVector A=RailPoint(I),B=RailPoint(I+1);
    const FVector T0=I>0?B-RailPoint(I-1):B-A;
    const FVector T1=I+2<=Spans?RailPoint(I+2)-A:B-A;
    const FVector Along=FMath::Lerp(T0.GetSafeNormal(),T1.GetSafeNormal(),Index-I).GetSafeNormal();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Along).GetSafeNormal();
    const double Lateral=LineAcceleration(Progress,bCityBound).Dot(Right);
    const FVector Up=FVector::UpVector+Right*FMath::Clamp(Lateral/2.12,-.213,.213);
    Car->SetRelativeLocationAndRotation(FMath::Lerp(A,B,Index-I)*100.,FRotationMatrix::MakeFromXZ(Along,Up).ToQuat());
    PositionRunningGear(Index);
    // Travel is keyed to the existing jerk-limited line clock. Both landing
    // gaps and the door state also restore correctly after a time jump.
    const double Close=FMath::SmoothStep(0.,1.45,FMath::Min(Progress,1.-Progress)*TripSeconds);
    for(int32 Leaf=0;Leaf<SaloonLeaves.Num();++Leaf)
        if(auto* Pane=SaloonLeaves[Leaf].Get())
            Pane->SetRelativeLocation(FVector((Leaf==0?-1.:1.)*FMath::Lerp(163.6,52.3,Close),182.6,0.));
}
void ASurveyPort::ArriveAtPlatform()
{
    Progress=1.;
    PositionCar();
    Traction->SetVolumeMultiplier(.12f);
    Traction->SetPitchMultiplier(.8f);
    if(FParse::Param(FCommandLine::Get(),TEXT("SurveyDynamicsTrace")))
        UE_LOG(LogTemp,Display,TEXT("Meridian Express passenger arrival | %s"),bCityBound?TEXT("Civic Commons"):TEXT("Spaceport"));
}
void ASurveyPort::RestoreService(bool CityBound,double Fraction)
{
    bCityBound=CityBound;
    Progress=FMath::Clamp(Fraction,0.,1.);
    PositionCar();
}
FVector ASurveyPort::StationExit(bool City) const
{
    FVector P=RailPoint(City?Spans:0); P.Y+=5.2; P.Z=Ground(P.X,P.Y)+2.01;
    return GetActorTransform().TransformPosition(P*100.);
}
FVector ASurveyPort::PassengerEye() const {return Car->GetComponentTransform().TransformPosition(FVector(260.,0.,304.));}
FVector ASurveyPort::PlatformTarget(bool City) const
{
    if(IsMoving() || City!=bCityBound) return StationExit(City);
    return CarFrame().TransformPosition(FVector(0.,164.,320.));
}
bool ASurveyPort::AtCarDoor(const FVector& Eye) const
{
    const FVector Local=CarFrame().InverseTransformPosition(Eye);
    return FMath::Abs(Local.X)<=101. && Local.Y>=90. && Local.Y<=232. && FMath::Abs(Local.Z-320.)<=40.;
}
int ASurveyPort::NearbyStation(const FVector& P) const
{
    for(int I=0;I<2;++I) if(FVector::DistSquared(P,StationExit(I!=0))<FMath::Square(1400.)) return I;
    return INDEX_NONE;
}
bool ASurveyPort::RequestTrip(int Station)
{
    if(IsMoving() || (Station!=0 && Station!=1)) return false;
    const bool Occupied=(Station==int(bCityBound));
    bCityBound=!bCityBound; Progress=0.; PositionCar();
    return Occupied;
}
void ASurveyPort::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    BuildDistricts();
    PositionCar();
}
void ASurveyPort::BuildDistricts()
{
    TArray<FTransform> Parts[LayerCount];
    TArray<float> TerraceData,StreetData,WorkroomData[2];
    FVector3f Address(1.43f,.32f,.16f);
    auto Block=[&](ELayer L,double E,double N,double Base,double W,double D,double H,double Yaw=0.){
        Parts[L].Emplace(FRotator(0,Yaw,0),FVector(E,N,Base+H*.5)*100.,FVector(W,D,H));
        if(L==Glass || L==Drum)WorkroomData[L==Glass?0:1].Append({Address.X,Address.Y,Address.Z});
        if(L==Asphalt)StreetData.Append({float(W),float(D),.5f});
    };
    auto Beam=[&](ELayer L,FVector A,FVector B,double Width,double Depth){
        const double Length=(B-A).Size()+.08;
        Parts[L].Emplace((B-A).Rotation(),(A+B)*50.,FVector(Length,Width,Depth));
        if(L==Asphalt)StreetData.Append({float(Length),float(Width),.15f});
    };
    auto Pad=[&](double E,double N,double W,double D,double Z){
        Block(Asphalt,E,N,Z-.8,W,D,.8);
        for(int S:{-1,1}){
            Block(Paint,E,N+S*D*.39,Z,W*.62,.45,.04);
            Block(Paint,E+S*W*.40,N,Z,.45,D*.60,.04);
            Block(Paint,E+S*W*.052,N,Z,.85,D*.21,.04);
            for(int T:{-1,1})Block(IceLight,E+S*W*.44,N+T*D*.43,Z,2.7,.55,.21);
        }
        Block(Paint,E,N,Z,W*.11,.85,.04);
    };
    // Interstellar terminal: three light stands, four satellite concourses with
    // four heavy stands each, connected service aprons and open repair hangars.
    Block(Concrete,0,0,-1,86,192,1.21);
    for(int I=0;I<19;++I){
        const FVector P=GetActorTransform().InverseTransformPosition(PadPosition(I))/100.;
        Pad(P.X,P.Y,I<3?54.:119.,I<3?50.:77.,P.Z);
    }
    for(int S:{-1,1}){
        Block(Glass,42,S*62,0,22,77,13);
        Block(Shell,42,S*62,13,29,84,1.2);
        Block(Asphalt,-308,S*103,Ground(-308,S*103)-2,580,25,3.);
        for(int Wing=0;Wing<2;++Wing){
            const double E=-145.-317.*Wing,N=S*202.;
            double G=Ground(E,N);
            for(int A:{-1,1})for(int B:{-1,1}) G=FMath::Max(G,Ground(E+A*142.,N+B*101.));
            G+=.6;
            Block(Concrete,E,N,G-13,284,202,13.5);
            Block(Glass,E,N,G+.5,250,22,17);
            Block(Shell,E,N,G+17.5,265,31,2.2);
            for(int J:{-1,1}) for(int K:{-1,1}){
                const double X=E+J*69.,Y=N+K*58.;

                Block(Alloy,X,Y-K*35.,G+4,5.5,18,4);
            }
        }
        // Cargo yard and maintenance sheds, with their doors facing the aprons.
        for(int I=0;I<3;++I){
            const double E=-107.-158.*I,N=350.*S,G=Ground(E,N);
            Block(Concrete,E,N+34*S,G-2,130,3,31);
            for(int K:{-1,1})Block(Alloy,E+K*64,N,G-2,3,70,31);
            Block(Shell,E,N,G+29,135,75,2.6);
            Block(AmberLight,E,N-35*S,G+28,119,.6,.48);
        }
    }
    Block(Mast,-65,78,0,14,14,65);Block(Drum,-65,78,64,31,31,9);
    Block(Shell,-65,78,73,30,29,1.6,22);Block(Mast,-65,78,74,1.4,1.4,17);
    // The plan is surveyed east and north of the Civic Commons terminus.
    // The port, railway and civic axis are independent of the lease boundaries.
    TArray<FString> Plan;
    const FString PlanPath=FPaths::ProjectContentDir()/TEXT("SurveyData/MeridianDistricts.csv");
    if(!FFileHelper::LoadFileToStringArray(Plan,*PlanPath) || Plan.Num()<2)
    {
        UE_LOG(LogTemp,Error,TEXT("Missing Meridian street survey %s"),*PlanPath);
        return;
    }
    for(int32 I=1;I<Plan.Num();++I)
    {
        TArray<FString> Line;
        Plan[I].ParseIntoArray(Line,TEXT(","),false);
        if(!((Line.Num()==6 && Line[0]==TEXT("R")) || (Line.Num()==10 && Line[0]==TEXT("P"))))
        {
            UE_LOG(LogTemp,Error,TEXT("Malformed street survey at line %d"),I+1);
            return;
        }
        auto Value=[&](int32 C){return FCString::Atod(*Line[C]);};
        const double East=Value(1),X=CityStation+East,Y=Value(2);
        const double W=Value(3),D=Value(4),Yaw=Value(5);
        if(Line.Num()==6)
        {
            const double EndX=CityStation+W;
            // Different wearing courses meet just below the top of the kerb.
            const double Top=Yaw>17.?.115:Yaw>10.?.085:.06;
            Beam(Asphalt,{X,Y,Ground(X,Y)+Top-.27},{EndX,D,Ground(EndX,D)+Top-.27},Yaw,.54);
            continue;
        }
        const int32 Use=FCString::Atoi(*Line[6]),Ward=FCString::Atoi(*Line[7]);
        const int32 Terrace=FCString::Atoi(*Line[8]),Lot=FCString::Atoi(*Line[9]);
        FRandomStream Lease(18432+Ward*5041+Terrace*101+Lot);
        const FQuat Bearing=FRotator(0.,Yaw,0.).Quaternion();
        const FVector U=Bearing.GetAxisX(),V=Bearing.GetAxisY();
        const FVector Centre(X,Y,Ground(X,Y));
        auto Elevation=[&](const FVector& Offset){return Ground(X+Offset.X,Y+Offset.Y);};
        const double SlopeU=(Elevation(U*(W*.5))-Elevation(U*(-W*.5)))/W;
        const double SlopeV=(Elevation(V*(D*.5))-Elevation(V*(-D*.5)))/D;
        const FQuat Grade=FRotationMatrix::MakeFromXY(U+FVector(0,0,SlopeU),V+FVector(0,0,SlopeV)).ToQuat();
        // Lift the terrace only enough to clear local high points. Skirt the low side.
        double Highest=0.,Lowest=0.;
        for(int A=-1;A<=1;++A)for(int B=-1;B<=1;++B)
        {
            const double DX=A*.5*W,DY=B*.5*D;
            const double Residual=Elevation(U*DX+V*DY)-Centre.Z-DX*SlopeU-DY*SlopeV;
            Highest=FMath::Max(Highest,Residual);Lowest=FMath::Min(Lowest,Residual);
        }
        const double DeckZ=Centre.Z+Highest+.205,Depth=Highest-Lowest+1.25;
        Parts[BlockDeck].Emplace(Grade,(FVector(X,Y,DeckZ)-Grade.GetUpVector()*(Depth*.5))*100.,FVector(W,D,Depth));
        auto Hub=[&](double E,double N,double Radius){
            return 1.-FMath::SmoothStep(0.,Radius,FMath::Sqrt(FMath::Square(East-E)+FMath::Square(Y-N)));
        };
        const double Core=Hub(210.,130.,1990.);
        const double Schools=Hub(-2044.,2264.,940.)+.78*Hub(2021.,-2144.,820.);
        const double Centres=Hub(-2597.,-2195.,1230.)+.92*Hub(2525.,2247.,1350.)+.78*Hub(-3180.,-485.,990.);
        const double Spine=1.-FMath::SmoothStep(120.,680.,FMath::Abs(Y));
        const double Radius=FMath::Sqrt(FMath::Square(East/4900.)+FMath::Square(Y/4470.));
        const double Fringe=FMath::SmoothStep(.71,1.07,Radius);
        const float Patina=.02f+.96f*FRandomStream(79*Ward+135*Terrace+Lot).GetFraction();
        TerraceData.Append({float(W),float(D),float(Use)+Patina,float(Fringe),
            float(FMath::Clamp(FMath::Sqrt(SlopeU*SlopeU+SlopeV*SlopeV)*25.,0.,1.)),(Terrace&1)?.75f:.25f});
        const float Vintage=.65f*FRandomStream(73501+Ward*321).GetFraction()+.35f*FRandomStream(9350+Ward*217+Terrace*37).GetFraction();
        Address=FVector3f(float(Use)+Patina,Vintage,float(Fringe));
        const bool Foundry=Use==4,Service=Use==3;
        const bool Court=Use==0,Science=Use==5;
        const bool BigHall=(Foundry || Service || Fringe>.73);
        const bool Garden=(Use==1 || Science) && W>176. && D>159. && Lease.FRand()<.092;
        if(Garden)
        {
            Block(Drum,X,Y,DeckZ-1.,142.,142.,4.,Yaw);
            Block(Dome,X,Y,DeckZ-24.,131.,131.,54.,Yaw);
            for(int Side:{-1,1})
            {
                const FVector P=Centre+U*(Side*73.);
                Block(Shell,P.X,P.Y,DeckZ,20.,38.,8.,Yaw);
            }
            continue;
        }
        // Match the long elevations to the sidings. The original courts have
        // short frontages and a shared lane, in contrast with the later campus.
        const int32 NX=BigHall?(W>302.?2:1):FMath::Clamp(FMath::RoundToInt(W/(Court?57.:81.)),1,4);
        const int32 NY=Foundry || Fringe>.61?1:FMath::Clamp(FMath::RoundToInt(D/(Service?109.:77.)),1,3);
        const double PitchX=W/NX,PitchY=D/NY;
        const double Setback=Foundry?.232:Service?.131:Court?.029:.065;
        const double Side=(Terrace&1)?1.:-1.;
        const double RowHeight=Lease.FRandRange(.71f,1.21f);
        for(int32 J=0;J<NY;++J)for(int32 K=0;K<NX;++K)
        {
            if((K+J)>0 && Lease.FRand()<Fringe*.39)continue;
            Address.X=float(Use)+.04f+.92f*FMath::Frac(Patina+.227f*K+.164f*J);
            const double DX=(K+.5-.5*NX)*PitchX+PitchX*Lease.FRandRange(-.062f,.062f);
            const double DY=(J+.5-.5*NY)*PitchY+PitchY*(Side*Setback*.58+Lease.FRandRange(-.018f,.018f));
            const FVector P=Centre+U*DX+V*DY;
            const double Z=DeckZ+DX*SlopeU+DY*SlopeV;
            const double Bw=FMath::Min(BigHall?177.:64.,PitchX*Lease.FRandRange(Court?.61f:.423f,BigHall?.738f:.685f));
            const double Bd=FMath::Min(BigHall?101.:74.,PitchY*Lease.FRandRange(Foundry?.34f:.475f,Foundry?.533f:.65f));
            const double Body=Foundry?14.:Service?22.:Court?35.:Science?43.:Use==2?52.:68.;
            const double Focus=BigHall?7.*Spine:Core*161.+Centres*135.+Schools*97.+Spine*49.;
            const double H=FMath::Clamp((Body+Focus)*RowHeight*Lease.FRandRange(.73f,1.19f)*(1.-.57*Fringe),10.,310.);
            const bool Round=!BigHall && (Science?Lease.FRand()<.58:!Court && Lease.FRand()<.115);
            if(Round)
            {
                Block(Concrete,P.X,P.Y,Z-2.,Bw+9.,Bd+8.,6.,Yaw);
                Block(Drum,P.X,P.Y,Z+4.,Bw,Bd,H*.73,Yaw);
                Block(Dome,P.X,P.Y,Z+H*.73,Bw*1.02,Bd*1.02,8.,Yaw);
            }
            else
            {
                const bool Reverse=BigHall && Side<0.;
                const double Frontage=Yaw+(Reverse?180.:0.);
                const FVector Q=P+(Reverse?-U:U);
                Block(Concrete,P.X,P.Y,Z-2.,Bw+6.,Bd+6.,7.,Frontage);
                Block(Glass,P.X,P.Y,Z+5.,Bw,Bd,H*.72,Frontage);
                Block(Shell,P.X,P.Y,Z+5.+H*.72,Bw+2.,Bd+2.,1.5,Frontage);
                Block(Glass,Q.X,Q.Y,Z+6.5+H*.72,Bw*.78,Bd*.83,H*.28,Frontage);
                Block(Shell,Q.X,Q.Y,Z+6.5+H,Bw*.83,Bd*.90,1.8,Frontage);
                if(H>135.)
                {
                    const FVector ServiceCore=P-U*(Bw*.48)+V*(Bd*.38);
                    Block(Alloy,ServiceCore.X,ServiceCore.Y,Z+5.,2.4,3.2,H*.86,Yaw);
                }
            }
        }
    }
    // Civic commons at the end of the express, crowned by a stepped beacon.
    Address=FVector3f(1.87f,.8f,.12f);
    const double Civic=Ground(CityStation,78.);
    for(int Tier=0;Tier<5;++Tier){
        const double W=81.-12.*Tier;
        Block(Drum,CityStation,78.,Civic+Tier*80.,W,W*.77,81.);
        Block(Shell,CityStation,78.,Civic+Tier*80.+78.,W*1.03,W*.82,2.8,18.);
    }
    Block(Mast,CityStation,78.,Civic+400.,2,2,37);
    for(int I=0;I<Spans;++I){
        const FVector A=RailPoint(I),B=RailPoint(I+1);
        Beam(Alloy,A-FVector(0,0,1.15),B-FVector(0,0,1.15),5.6,2.3);
        for(int S:{-1,1}) Beam(IceLight,A+FVector(0,S*2.58,.04),B+FVector(0,S*2.58,.04),.19,.14);
        const double Z=Ground(A.X,A.Y);
        if(A.Z-Z>2.)Block(Concrete,A.X,A.Y,Z-1,3.3,4.,A.Z-Z);
    }
    for(int I:{0,Spans}){
        const FVector P=RailPoint(I); const double Z=Ground(P.X,P.Y);
        const FVector End=P+(P-RailPoint(I==0?1:Spans-1)).GetSafeNormal()*25.;
        Beam(Alloy,P-FVector(0,0,1.15),End-FVector(0,0,1.15),5.6,2.3);
        for(int Side:{-1,1}) Beam(IceLight,P+FVector(0,Side*2.58,.04),End+FVector(0,Side*2.58,.04),.19,.14);
        Block(Concrete,P.X,P.Y+7,Z-.9,52,9,1.15);
        Block(AmberLight,P.X,P.Y+3.4,Z+.25,48,.32,.07);
        // The car entrance is 1.47 m above its rail root. Bring the pedestrian platform
        // to that sill with a staircase facing the car's actual centre door.
        for(int Step=0;Step<9;++Step)
        {
            const double Y=P.Y+5.05-.37*Step,Top=Z+.25+(Step+1)*.196;
            Block(Concrete,P.X,Y,Z+.24,1.92,.39,Top-Z-.24);
            Block(Alloy,P.X,Y-.06,Top,1.96,.265,.025);
            Block(Paint,P.X,Y+.135,Top+.001,1.83,.045,.018);
            if(Step%4==0) for(double Side:{-1.,1.}) Block(Alloy,P.X+Side*.93,Y,Top,.048,.048,.87);
        }
        for(double Side:{-1.,1.}) Beam(Alloy,FVector(P.X+Side*.93,P.Y+5.08,Z+1.34),
            FVector(P.X+Side*.93,P.Y+1.99,Z+2.92),.055,.055);
        const FVector Sill(P.X,P.Y+1.55,Z+1.84),Landing(P.X,P.Y+2.11,Z+2.035);
        const FQuat Bridge=FRotationMatrix::MakeFromYZ((Landing-Sill).GetSafeNormal(),FVector::ZAxisVector).ToQuat();
        Parts[Alloy].Emplace(Bridge,((Sill+Landing)*.5-Bridge.GetUpVector()*.02)*100.,
            FVector(1.82,(Landing-Sill).Size(),.04));
    }
    for(int I=0;I<LayerCount;++I){
        auto* L=DistrictGeometry[I].Get();
        const FString Path=FString::Printf(TEXT("/Game/Survey/Port/M_%s"),Materials[I]);
        if(auto* M=LoadObject<UMaterialInterface>(nullptr,*Path))L->SetMaterial(0,M);
        L->ClearInstances();
        if(I==BlockDeck)
        {
            L->SetNumCustomDataFloats(6);
            if(auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Survey/Fieldwork/M_Terrace")))
                L->SetMaterial(0,M);
        }
        if(I==Asphalt)
        {
            if(auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Survey/Fieldwork/M_EstateRoad")))
                L->SetMaterial(0,M);
        }
        TArray<float>* Data=I==BlockDeck?&TerraceData:I==Glass?&WorkroomData[0]:
            I==Drum?&WorkroomData[1]:I==Asphalt?&StreetData:nullptr;
        if(Data && I!=BlockDeck)L->SetNumCustomDataFloats(3);
        L->AddInstances(Parts[I],false,false,false);
        if(Data && !Data->IsEmpty())
        {
            check(Data->Num()==L->NumCustomDataFloats*L->GetInstanceCount());
            static_cast<UInstancedStaticMeshComponent*>(L)->SetCustomData(0,L->GetInstanceCount()-1,*Data,true);
        }
    }
    PositionCar();
}
