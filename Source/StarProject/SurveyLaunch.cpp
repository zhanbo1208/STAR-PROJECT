#include "SurveyLaunch.h"
#include "SurveyMode.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"

// The rig and authored pivots come from the OrbitsAndFlight Survey Launch.
// The game owns movement, gravity, docking and the pilot's eye.
namespace LaunchRig
{
constexpr double AftPivotY=108.,NosePivotY=88.;
const FVector UpperHinge(87.5,121.8,-29.8), MidHinge(87.5,292.,-107.5);
const TCHAR* LegNames[]={TEXT("AftPortLeg"),TEXT("AftStarboardLeg"),TEXT("NosePortLeg"),TEXT("NoseStarboardLeg")};
FVector Pivot(int I){return FVector(I<2?-461.:103.,(I%2?1.:-1.)*(I<2?AftPivotY:NosePivotY),-44.);}
double Phase(double Value,double Start,double End){return FMath::SmoothStep(Start,End,Value);}
FVector RailCentre(double Y) { return FVector(38.5,Y,55.25+(174.-Y)*(165./236.)); }

inline void Configure(UPrimitiveComponent& Depth)
{
    Depth.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Depth.SetCanEverAffectNavigation(false);
    Depth.SetRenderInMainPass(false);
    Depth.SetRenderInDepthPass(false);
    Depth.SetVisibleInRayTracing(false);
    Depth.bVisibleInReflectionCaptures=false;
    Depth.bVisibleInRealTimeSkyCaptures=false;
    Depth.bUseAsOccluder=false;
    Depth.bAffectDistanceFieldLighting=false;
    Depth.bAffectDynamicIndirectLighting=false;
    Depth.SetCastShadow(true);
    Depth.ComponentTags.AddUnique(TEXT("OpaqueDepth"));
}

enum class EContactPart { Hull, Stair, Shoe };
EContactPart ContactPart(const FKConvexElem& Convex)
{
    const FVector C=Convex.CalcAABB(FTransform::Identity,FVector::OneVector).GetCenter();
    if(C.Y>=145. && C.Y<=430. && C.X>66. && C.X<139. && C.Z<0.) return EContactPart::Stair;
    if(C.Z< -94. && FMath::Abs(C.Y)>101. && FMath::Abs(C.Y)<180. &&
        (C.X< -425. || (C.X>140. && C.X<280.))) return EContactPart::Shoe;
    return EContactPart::Hull;
}
}

ASurveyLaunch::ASurveyLaunch()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("LaunchFrame")));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

UStaticMeshComponent* ASurveyLaunch::Part(const FString& Name, const FString& Asset,
    USceneComponent* Parent, const FString& Shadow)
{
    auto Make = [this](const FString& Id, const FString& Path, USceneComponent* Mount)
    {
        auto* Component = NewObject<UStaticMeshComponent>(this, FName(*Id));
        Component->SetupAttachment(Mount);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetCanEverAffectNavigation(false);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        return Component;
    };
    const TCHAR* Folder = Asset.StartsWith(TEXT("Crew")) ? TEXT("/Game/Survey/CrewCabin/") : TEXT("/Game/Survey/Ship/Mechanisms/");
    auto* Surface = Make(Name, Folder + Asset, Parent);
    // Exterior panels receive the hangar work lights. Leave the panel and
    // the cabin on their own interior lights.
    if (Name!=TEXT("FlightDeck") && (Parent==RootComponent || Parent->GetFName()!=TEXT("FlightDeck")))
        Surface->SetLightingChannels(true,false,true);
    if (!Shadow.IsEmpty())
    {
        auto* Depth = Make(Name + TEXT("Cast"), TEXT("/Game/Survey/Fieldwork/") + Shadow + TEXT("Occluder"), Surface);
        if (Depth->GetStaticMesh())
        {
            LaunchRig::Configure(*Depth);
            Depth->bCastShadowAsTwoSided = Shadow == TEXT("Fuselage");
            Surface->SetCastShadow(false);
        }
        Surface->RegisterComponent();
        Depth->RegisterComponent();
    }
    else Surface->RegisterComponent();
    return Surface;
}

void ASurveyLaunch::Assemble()
{
    using namespace LaunchRig;
    auto* Shell = Part(TEXT("Airframe"), TEXT("CrewFuselage"), RootComponent, TEXT("Fuselage"));
    auto* Cabin = Part(TEXT("FlightDeck"), TEXT("CrewInterior"), RootComponent, TEXT("Cabin"));
    Part(TEXT("PressureCollar"), TEXT("PressureCollar"), Shell, TEXT("Collar"));
    CrewHatch = Part(TEXT("PressureHatch"), TEXT("CrewHatch"), Shell, TEXT("Hatch"));
    CrewHatch->SetRelativeLocation({41.,125.,-29.});
    CrewHandle = Part(TEXT("LatchSpindle"), TEXT("CrewHandle"), CrewHatch);
    CrewHandle->SetRelativeLocation({75.,6.,104.});

    for (int I=0; I<4; ++I)
    {
        const FString Leg(LegNames[I]), Base=Leg.LeftChop(3);
        const FString Shoe=Base+TEXT("Shoe"), Pad=Base+TEXT("Pad");
        Legs[I]=Part(Leg, Leg, Shell, Leg);
        Shoes[I]=Part(Shoe, Shoe, Legs[I], Shoe);
        Pads[I]=Part(Pad, Pad, Shoes[I], TEXT("Sole"));
    }
    for (int I=0; I<20; ++I)
        Doors[I]=Part(FString::Printf(TEXT("GearBay%d"),I), TEXT("GearWellDoor"), Shell, TEXT("GearWellDoor"));

    StairHead=Part(TEXT("UpperStair"), TEXT("CrewStairHead"), Shell, TEXT("UpperStep"));
    StairFoot=Part(TEXT("LowerStair"), TEXT("CrewStairFoot"), StairHead, TEXT("CrewStairFoot"));
    UpperRail=Part(TEXT("UpperStairRail"), TEXT("CrewUpperRail"), StairHead, TEXT("CrewUpperRail"));
    LowerRail=Part(TEXT("LowerStairRail"), TEXT("CrewLowerRail"), StairFoot, TEXT("CrewLowerRail"));
    StairDoor=Part(TEXT("StairCassetteDoor"), TEXT("StairBayDoor"), Shell, TEXT("StairBayDoor"));
    StairDoor->SetRelativeLocation({60.,142.,-94.});
    auto* Cassette=Part(TEXT("StairCassette"), TEXT("CrewExtensionCassette"), StairFoot);
    Cassette->SetRelativeLocationAndRotation(FVector(0.,69.35,-82.50),FQuat(FVector::XAxisVector,FMath::DegreesToRadians(-34.9)));
    for(int I=0;I<6;++I)
    {
        Jets[I]=Part(*FString::Printf(TEXT("Exhaust%d"),I),TEXT("ExhaustStream"),Shell);
        const bool Aft=I<2;
        Jets[I]->SetRelativeLocationAndRotation(Aft?FVector(-720.,I?78.:-78.,67.):
            FVector(I<4?-310.:255.,I%2?77.:-77.,I<4?-108.:-74.),Aft?FRotator(0,180,0):FRotator(-90,0,0));
        Jets[I]->SetCastShadow(false);
        Jets[I]->SetBoundsScale(1.70f);
        Jets[I]->SetReceivesDecals(false);
        Jets[I]->SetVisibility(false);
    }
    const TCHAR* Parts[]={TEXT("CrewStick"),TEXT("CrewThrottle"),TEXT("CrewLiftLever"),TEXT("CrewPedalL"),TEXT("CrewPedalR")};
    const FVector Pivots[]={{448.,0.,83.},{455.,-47.8,82.3},{455.,-57.,82.3},{492.,-25.7,40.5},{492.,25.7,40.5}};
    for(int I=0;I<UE_ARRAY_COUNT(Parts);++I)
    {
        const FString Name(Parts[I]);
        Controls[I]=Part(Name,Name,Cabin,I<3?Name:FString());
        Controls[I]->SetRelativeLocation(Pivots[I]);
    }
    auto* Flood=NewObject<UPointLightComponent>(this);
    Flood->SetupAttachment(Cabin);
    Flood->SetRelativeLocation({428.,15.,155.});
    Flood->SetIntensityUnits(ELightUnits::Lumens);
    Flood->SetIntensity(28.f);
    Flood->SetSourceRadius(14.f);
    Flood->SetLightColor(FLinearColor(1.f,.499f,.190f));
    Flood->SetAttenuationRadius(188.f);
    Flood->SetCastShadows(false);
    Flood->RegisterComponent();
    for (int I=0; I<2; ++I)
    {
        auto* Dome=NewObject<USpotLightComponent>(this);
        Dome->SetupAttachment(Cabin);
        Dome->SetRelativeLocationAndRotation(FVector(I?185.:-4.,0.,163.),FRotator(-90.,0.,0.));
        Dome->SetIntensityUnits(ELightUnits::Lumens);
        Dome->SetIntensity(I?152.f:132.f);
        Dome->SetLightColor(FLinearColor(1.f,.455f,.153f));
        Dome->SetInnerConeAngle(54.f);
        Dome->SetOuterConeAngle(79.f);
        Dome->SetSourceRadius(15.f);
        Dome->SetAttenuationRadius(295.f);
        Dome->SetCastShadows(true);
        Dome->RegisterComponent();
    }
    for (const FVector Location : {FVector(660.,815.,505.), FVector(-820.,-620.,460.), FVector(-510.,640.,35.)})
    {
        auto* Fill=NewObject<UPointLightComponent>(this);
        Fill->SetupAttachment(RootComponent);
        Fill->SetRelativeLocation(Location);
        Fill->SetLightingChannels(false,false,true);
        Fill->SetIntensityUnits(ELightUnits::Lumens);
        Fill->SetIntensity(Location.X>0.?1160.f:510.f);
        Fill->SetLightColor(FLinearColor(.72f,.86f,1.f));
        Fill->SetAttenuationRadius(1970.f);
        Fill->SetSourceRadius(135.f);
        Fill->SetSpecularScale(.32f);
        Fill->SetCastShadows(false);
        Fill->RegisterComponent();
        ApronLights.Add(Fill);
    }
    BuildContacts(Shell->GetStaticMesh());
    SetGear(0.);
    SetAccess(0.,false);
    InstallDeck(Cabin);
}

// The imported hull contains all 54 convexes in the parked pose. Separate
// the moving parts so a folded stair cannot support or block a walking suit.
void ASurveyLaunch::BuildContacts(UStaticMesh* Hull)
{
    using namespace LaunchRig;
    TArray<FVector> GearPoints;
    TArray<int32> HullTriangles, GearTriangles;
    TArray<FBox> Steps;
    if (Hull && Hull->GetBodySetup())
        for (const FKConvexElem& Cell : Hull->GetBodySetup()->AggGeom.ConvexElems)
        {
            const EContactPart Type=ContactPart(Cell);
            if (Type==EContactPart::Stair)
            {
                Steps.Add(Cell.CalcAABB(FTransform::Identity,FVector::OneVector));
                continue;
            }
            auto& Points=Type==EContactPart::Hull?HullPoints:GearPoints;
            auto& Indices=Type==EContactPart::Hull?HullTriangles:GearTriangles;
            const int32 Base=Points.Num();
            for (const FVector& Vertex : Cell.VertexData)
                Points.Add(Cell.GetTransform().TransformPosition(Vertex));
            for (int32 Index : Cell.GetChaosConvexIndices()) Indices.Add(Base+Index);
        }

    // Use the same query geometry as the original ship. Only triangulate
    // the authored contact cells, never the high-detail display meshes.
    auto Contact=[this](FName Name,const TArray<FVector>& Vertices,const TArray<int32>& Indices)
    {
        auto* Shape=NewObject<UProceduralMeshComponent>(this,Name);
        Shape->SetupAttachment(RootComponent);
        Shape->SetCanEverAffectNavigation(false);
        Shape->SetVisibility(false);
        Shape->SetCastShadow(false);
        Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
        Shape->SetCollisionResponseToChannel(ECC_GameTraceChannel2,ECR_Block);
        Shape->RegisterComponent();
        Shape->CreateMeshSection_LinearColor(0,Vertices,Indices,{},{},{},{},true);
        return Shape;
    };
    Contact(TEXT("LaunchHull"),HullPoints,HullTriangles);
    Feet=Contact(TEXT("LaunchGear"),GearPoints,GearTriangles);
    // The seven treads and the landing are thin, axis-aligned slabs in
    // hull space. Use individual boxes so each has a queryable broadphase
    // bound even when the flight is hidden and re-enabled.
    for (const FBox& Slab : Steps)
    {
        auto* Step=NewObject<UBoxComponent>(this);
        Step->SetupAttachment(RootComponent);
        Step->SetGenerateOverlapEvents(false);
        Step->SetBoxExtent(Slab.GetExtent());
        Step->SetRelativeLocation(Slab.GetCenter());
        Step->SetCollisionResponseToAllChannels(ECR_Ignore);
        Step->SetCollisionResponseToChannel(ECC_GameTraceChannel3,ECR_Block);
        Step->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Step->RegisterComponent();
        Treads.Add(Step);
    }
    Seal=NewObject<UBoxComponent>(this,TEXT("LaunchSeal"));
    Seal->SetupAttachment(CrewHatch);
    Seal->SetBoxExtent({46.5,6.,101.});
    Seal->SetRelativeLocation({46.5,0.,101.});
    Seal->SetCollisionResponseToAllChannels(ECR_Ignore);
    Seal->SetCollisionResponseToChannel(ECC_GameTraceChannel2,ECR_Block);
    Seal->RegisterComponent();
}

FVector ASurveyLaunch::Foot(int Index)
{
    return FVector(Index<2?-613.:253.,(Index%2?1.:-1.)*(Index<2?163.:151.),-220.);
}

double ASurveyLaunch::SupportHeight(FVector LocalUp) const
{
    double Height=0.;
    for (const FVector& P : HullPoints) Height=FMath::Max(Height,-P.Dot(LocalUp));
    for (int I=0; I<4; ++I) Height=FMath::Max(Height,-Foot(I).Dot(LocalUp));
    return Height;
}

void ASurveyLaunch::SetGear(double Stow)
{
    using namespace LaunchRig;
    Gear=1.-Stow;
    Feet->SetCollisionEnabled(Gear>.98?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    // The mount datum in the interchange file is also used by the collision drawing.
    // Swing the visual knuckle about the journal below the deck, keeping the
    // original datum and four contact points. The oleo takes up the extra
    // length around bottom dead centre before the foot can lift off the apron.
    const double Fold=1.-Gear;
    for(int I=0;I<4;++I)
    {
        const double Side=I%2?1.:-1., End=I<2?-1.:1.;
        const FVector Datum=Pivot(I);
        const FVector Journal(I<2?-535.:175.,Side*(I<2?116.:110.),-116.);
        const FVector Rest=Foot(I)+FVector(0.,0.,31.);
        const FVector Spar=Rest-Journal;
        const double Length=Spar.Size();
        const double Rake=FMath::Atan2(Spar.X,-Spar.Z);
        const double Incline=FMath::Asin(Spar.Y/Length);
        const auto Orient=[](double Along,double Across)
        {
            return FQuat(FVector::YAxisVector,-Along)*FQuat(FVector::XAxisVector,Across);
        };
        const double Swing=Phase(Fold,.025,.785);
        const FQuat Bearing=Orient(FMath::Lerp(Rake,-End*UE_DOUBLE_HALF_PI,Swing),Incline*(1.-Phase(Fold,0.,.46)));
        const FQuat Q=Bearing*Orient(Rake,Incline).Inverse();
        const FVector Axis=Spar/Length;
        const double Drop=-Q.RotateVector(Axis).Z;
        const double Stroke=FMath::Min(FMath::Lerp(Length,93.,Phase(Fold,.03,.61)),
            (73.-.6*Phase(Fold,0.,.33))/FMath::Max(.01,Drop));
        const FVector Rail(0.,Side*95.-Journal.Y,0.);
        Legs[I]->SetRelativeLocationAndRotation(Journal+Rail*Phase(Fold,0.,.475)+Q.RotateVector(Datum-Journal),Q);
        Shoes[I]->SetRelativeLocation(Axis*(Stroke-Length));
        const FQuat Level=Q.Inverse();
        Pads[I]->SetRelativeLocationAndRotation(Rest-Datum+Level.RotateVector(FVector(0.,0.,-10.)),Level);
        Legs[I]->SetVisibility(Gear>.004,true);
        // Interleaved lamellae stack in the keel. The leading leaf stays
        // below the foot until the whole sole is inside the guide rails.
        for(int32 Leaf=0;Leaf<5;++Leaf)
        {
            const double Centre=FMath::Lerp(15.,44.7+25.*Leaf,Phase(Fold,.78+(4-Leaf)*.027,1.));
            auto* Panel=Doors[I+4*Leaf];
            Panel->SetRelativeLocation(FVector(I<2?-475.:91.,Side*Centre,-158.6+Leaf*1.92));
            Panel->SetRelativeScale3D(FVector(1.,Side,1.));
        }
    }
}

void ASurveyLaunch::SetAccess(double Travel, bool Docked)
{
    using namespace LaunchRig;
    const double Openness=Docked?Travel:Phase(Travel,.52,1.);
    const double Latch=Phase(Openness,0.,.26), Swing=Phase(Openness,.26,1.);
    CrewHatch->SetRelativeRotation(FQuat(FVector::ZAxisVector,FMath::DegreesToRadians(105.*Swing)));
    CrewHandle->SetRelativeRotation(FQuat(FVector::YAxisVector,FMath::DegreesToRadians(-62.*Latch)));
    Seal->SetCollisionEnabled(Swing<.99?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    Stair=Docked?0.:Phase(Travel,0.,.77);
    for(auto* Tread:Treads)
        Tread->SetCollisionEnabled(Stair>.99?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    const double Stow=1.-Stair;
    // The grab rail hinges above the tread nosings. Pins are collinear
    // with the stair rake, preserving the contact line of the pilot's glove.
    const FQuat RailFold(FVector(0.,1.,-165./236.).GetSafeNormal(),FMath::DegreesToRadians(90.*Phase(Stow,0.,.238)));
    const FVector Riser(0.,0.,23.3);
    const FVector Shift=Riser-RailFold.RotateVector(Riser);
    UpperRail->SetRelativeLocationAndRotation(RailCentre(237.)-FVector(0.,0.,88.)-UpperHinge+Shift,RailFold);
    LowerRail->SetRelativeLocationAndRotation(RailCentre(292.)-FVector(0.,0.,88.)-MidHinge+Shift,RailFold);
    // Two lanes in the drawer. Run the bottom flight aft along the
    // transverse spindle before rolling it alongside the landing.
    const FVector Knee(87.5,311.65,-126.);
    const double Cross=Phase(Stow,.09,.336);
    const double Turn=Phase(Stow,.298,.657);
    const double Flatten=Phase(Stow,.201,.65);
    const double Return=Phase(Stow,.628,.908);
    const FQuat Lower(FVector::XAxisVector,FMath::DegreesToRadians(184.*Turn));
    const FQuat Upper(FVector::XAxisVector,FMath::DegreesToRadians(31.*Flatten));
    StairFoot->SetRelativeLocationAndRotation(Knee-UpperHinge+FVector(-115.*Cross,0.,0.)+
        Lower.RotateVector(MidHinge-Knee),Lower);
    const FVector Pullout=Knee+FVector(0.,46.*Phase(Stow,0.,.28),57.8*Flatten);
    const FVector PivotNow=FMath::Lerp(Pullout,FVector(87.5,88.5,-68.2),Return);
    StairHead->SetRelativeLocationAndRotation(PivotNow+Upper.RotateVector(UpperHinge-Knee),Upper);
    StairHead->SetVisibility(Stair>.004,true);
    StairDoor->SetRelativeRotation(FQuat(FVector::XAxisVector,FMath::DegreesToRadians(90.*Phase(Stow,.89,1.))));
}
