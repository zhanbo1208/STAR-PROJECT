#include "ShipMechanisms.h"
#include "FieldworkDepth.h"
#include "CrewStairs.h"
#include "SurveyShip.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr double AftPivotY=108.,NosePivotY=88.;
const FVector UpperHinge(87.5,121.8,-29.8), MidHinge(87.5,292.,-107.5);
const TCHAR* LegNames[]={TEXT("AftPortLeg"),TEXT("AftStarboardLeg"),TEXT("NosePortLeg"),TEXT("NoseStarboardLeg")};
FVector Pivot(int I){return FVector(I<2?-461.:103.,(I%2?1.:-1.)*(I<2?AftPivotY:NosePivotY),-44.);}
double Phase(double Value,double Start,double End){return FMath::SmoothStep(Start,End,Value);}
}

void FShipMechanisms::Install(ASurveyShip& Ship)
{
    auto Mesh=[&](const TCHAR* Component,const TCHAR* Asset,USceneComponent* Parent)
    {
        auto* Part=Ship.CreateDefaultSubobject<UStaticMeshComponent>(Component);
        Part->SetupAttachment(Parent);
        const FString Name(Asset);
        const FString Path=Name==TEXT("FlightFuselage")?TEXT("/Game/Survey/CrewCabin/CrewFuselage"):
            Name==TEXT("StairHead")?TEXT("/Game/Survey/CrewCabin/CrewStairHead"):
            Name==TEXT("StairFoot")?TEXT("/Game/Survey/CrewCabin/CrewStairFoot"):
            Name.StartsWith(TEXT("Crew"))?FString(TEXT("/Game/Survey/CrewCabin/"))+Name:
            FString(TEXT("/Game/Survey/Ship/Mechanisms/"))+Name;
        Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        return Part;
    };
    Shell=Mesh(TEXT("ArticulatedFuselage"),TEXT("FlightFuselage"),Ship.GetRootComponent());
    // The pressure shell is modelled as formed sheets. Both faces obstruct direct sunlight.
    Shell->bCastShadowAsTwoSided=true;
    // A single two-sided projection retains the one-sided hatch opening.
    // The hatch and each moving part still cast from their own transforms.
    if(auto* Surface=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Survey/Fieldwork/FuselageOccluder")))
    {
        auto* CastShell=Ship.CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FuselageCast"));
        CastShell->SetupAttachment(Shell);
        CastShell->SetMobility(EComponentMobility::Movable);
        CastShell->SetStaticMesh(Surface);
        CastShell->bCastShadowAsTwoSided=true;
        FieldworkDepth::Configure(*CastShell);
        Shell->SetCastShadow(false);
    }
    auto RegisterDepth=[&](UStaticMeshComponent* Colour,FName Name,const TCHAR* Path)
    {
        auto* Depth=Ship.CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Depth->SetupAttachment(Colour);Depth->SetMobility(EComponentMobility::Movable);
        Depth->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Path));
        FieldworkDepth::Configure(*Depth);
        if(Depth->GetStaticMesh())Colour->SetCastShadow(false);
    };
    auto CastPart=[&](UStaticMeshComponent* Part,const FString& Model)
    {
        const FString Name=Part->GetName()+TEXT("Cast");
        const FString Path=FString(TEXT("/Game/Survey/Fieldwork/"))+Model+TEXT("Occluder");
        RegisterDepth(Part,FName(*Name),*Path);
    };
    auto* Collar=Mesh(TEXT("PressureCollar"),TEXT("PressureCollar"),Shell);
    RegisterDepth(Collar,TEXT("CollarCast"),TEXT("/Game/Survey/Fieldwork/CollarOccluder"));
    for(int I=0;I<4;++I)
    {
        Legs[I]=Mesh(LegNames[I],LegNames[I],Shell);
        const FString Shoe=FString(LegNames[I]).LeftChop(3)+TEXT("Shoe");
        Shoes[I]=Mesh(*Shoe,*Shoe,Legs[I]);
        const FString Pad=FString(LegNames[I]).LeftChop(3)+TEXT("Pad");
        Pads[I]=Mesh(*Pad,*Pad,Shoes[I]);
        for(int32 Leaf=0; Leaf<5; ++Leaf)
        {
            const int32 Slot=I+4*Leaf;
            Doors[Slot]=Mesh(*FString::Printf(TEXT("GearBay%d"),Slot),TEXT("GearWellDoor"),Shell);
            CastPart(Doors[Slot],TEXT("GearWellDoor"));
        }
        CastPart(Legs[I],LegNames[I]);
        CastPart(Shoes[I],Shoe);
        CastPart(Pads[I],TEXT("Sole"));
    }
    StairHead=Mesh(TEXT("UpperStair"),TEXT("StairHead"),Shell);
    RegisterDepth(StairHead,TEXT("UpperStepCast"),TEXT("/Game/Survey/Fieldwork/UpperStepOccluder"));
    StairFoot=Mesh(TEXT("LowerStair"),TEXT("StairFoot"),StairHead);
    StairFoot->SetRelativeLocation(MidHinge-UpperHinge);
    UpperRail=Mesh(TEXT("UpperStairRail"),TEXT("CrewUpperRail"),StairHead);
    LowerRail=Mesh(TEXT("LowerStairRail"),TEXT("CrewLowerRail"),StairFoot);
    auto RailPivot=[](double Y){return CrewStairs::RailCentre(Y)-FVector(0.,0.,88.);};
    UpperRail->SetRelativeLocation(RailPivot(237.)-UpperHinge);
    LowerRail->SetRelativeLocation(RailPivot(292.)-MidHinge);
    StairDoor=Mesh(TEXT("StairCassetteDoor"),TEXT("StairBayDoor"),Shell);
    CastPart(StairFoot,TEXT("CrewStairFoot"));
    CastPart(UpperRail,TEXT("CrewUpperRail"));
    CastPart(LowerRail,TEXT("CrewLowerRail"));
    CastPart(StairDoor,TEXT("StairBayDoor"));
    StairDoor->SetRelativeLocation(FVector(60.,142.,-94.));
    auto* Cassette=Mesh(TEXT("TelescopingStairCassette"),TEXT("CrewExtensionCassette"),StairFoot);
    Cassette->SetRelativeLocationAndRotation(FVector(0.,69.35,-82.50),FQuat(FVector::XAxisVector,FMath::DegreesToRadians(-34.9)));
    InstallBoardingExtension(Ship);
    for(int I=0;I<6;++I)
    {
        Jets[I]=Mesh(*FString::Printf(TEXT("Exhaust%d"),I),TEXT("ExhaustStream"),Shell);
        const bool Aft=I<2;
        Jets[I]->SetRelativeLocationAndRotation(Aft?FVector(-720.,I?78.:-78.,67.):
            FVector(I<4?-310.:255.,I%2?77.:-77.,I<4?-108.:-74.),Aft?FRotator(0,180,0):FRotator(-90,0,0));
        Jets[I]->SetCastShadow(false);
        Jets[I]->SetBoundsScale(1.70f);
        Jets[I]->SetReceivesDecals(false);
        Jets[I]->SetVisibility(false);
    }
    for(int I=0;I<2;++I)
    {
        auto* Spill=Ship.CreateDefaultSubobject<USpotLightComponent>(I?TEXT("StarboardPlumeLight"):TEXT("PortPlumeLight"));
        Spill->SetupAttachment(Shell);
        Spill->SetRelativeLocationAndRotation(FVector(-721.,I?78.:-78.,67.),FRotator(0.,180.,0.));
        Spill->SetIntensityUnits(ELightUnits::Lumens);
        Spill->SetLightColor(FLinearColor(.35f,.65f,1.f));
        Spill->SetIntensity(0.f);
        Spill->SetSourceRadius(17.f);
        Spill->SetAttenuationRadius(760.f);
        Spill->SetInnerConeAngle(29.f);
        Spill->SetOuterConeAngle(67.f);
        Spill->SetCastShadows(false);
        JetLights[I]=Spill;
    }
    LiftLight=Ship.CreateDefaultSubobject<UPointLightComponent>(TEXT("LiftExhaustSpill"));
    LiftLight->SetupAttachment(Shell);
    LiftLight->SetRelativeLocation(FVector(-15.,0.,-106.));
    LiftLight->SetIntensityUnits(ELightUnits::Lumens);
    LiftLight->SetLightColor(FLinearColor(.55f,.88f,1.f));
    LiftLight->SetAttenuationRadius(390.f);
    LiftLight->SetSourceRadius(33.f);
    LiftLight->SetIntensity(0.f);
    LiftLight->SetCastShadows(false);
    Pose();
}

void FShipMechanisms::ShowExterior(bool Visible){Shell->SetHiddenInGame(!Visible,true);}
void FShipMechanisms::SetOpticalSky(const FVector& Up,const FVector& Forward,float Daylight)
{
    const FVector4 Sky(Up,Daylight);
    if (!LastWindowSky.Equals(Sky,.003))
    {
        LastWindowSky=Sky;
        Shell->SetCustomPrimitiveDataVector4(0,Sky);
    }
    if (!LastWindowForward.Equals(Forward,.003))
    {
        LastWindowForward=Forward;
        Shell->SetCustomPrimitiveDataVector3(4,Forward);
    }
}
void FShipMechanisms::Board(bool Aboard)
{
    bBoarded=Aboard;
    if(!Aboard) SetPower(0.,0.);
}
void FShipMechanisms::ToggleGear(bool WeightOnGear)
{
    if(!bGearDown || !WeightOnGear) bGearDown=!bGearDown;
}
void FShipMechanisms::Transit(double Main,double Lift)
{
    bSurface=false;
    SetPower(Main,Lift,0.);
}
void FShipMechanisms::SetPower(double Main,double Lift,double AmbientPa)
{
    if(AmbientPa>=0.) AmbientAir=FMath::Clamp(FMath::Sqrt(AmbientPa/101325.),0.,1.);
    TargetMain=FMath::Clamp(Main,0.,1.);
    TargetLift=FMath::Clamp(Lift,0.,1.);
}
void FShipMechanisms::Restore(double Leg,double Step,bool Down,bool InSpace)
{
    Gear=FMath::Clamp(Leg,0.,1.);
    Stair=FMath::Clamp(Step,0.,1.);
    bSurface=!InSpace;
    bGearDown=Down;
    if(InSpace) Stair=0.;
    Pose();
}
void FShipMechanisms::Pose()
{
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
        const FVector Rest(I<2?-613.:253.,Side*(I<2?163.:151.),-189.);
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
            auto* Panel=Doors[I+4*Leaf].Get();
            Panel->SetRelativeLocation(FVector(I<2?-475.:91.,Side*Centre,-158.6+Leaf*1.92));
            Panel->SetRelativeScale3D(FVector(1.,Side,1.));
        }
    }
    const double MainDeployed=ExtensionLayout.Risers?FMath::Min(Stair/MainStairPhase,1.):Stair;
    const double Stow=1.-MainDeployed;
    // The grab rail hinges above the tread nosings. Pins are collinear
    // with the stair rake, preserving the contact line of the pilot's glove.
    const FQuat RailFold(FVector(0.,1.,-165./236.).GetSafeNormal(),FMath::DegreesToRadians(90.*Phase(Stow,0.,.238)));
    const FVector Riser(0.,0.,23.3);
    const FVector Shift=Riser-RailFold.RotateVector(Riser);
    UpperRail->SetRelativeLocationAndRotation(CrewStairs::RailCentre(237.)-FVector(0.,0.,88.)-UpperHinge+Shift,RailFold);
    LowerRail->SetRelativeLocationAndRotation(CrewStairs::RailCentre(292.)-FVector(0.,0.,88.)-MidHinge+Shift,RailFold);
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
    PoseBoardingExtension();
}
void FShipMechanisms::Advance(double Dt)
{
    const double OldGear=Gear, OldStair=Stair;
    Gear=FMath::FInterpConstantTo(Gear,bGearDown?1.:0.,Dt,1./1.75);
    AdvanceStair(Dt,!bBoarded && bSurface && Gear>.97);
    if(Gear!=OldGear || Stair!=OldStair) Pose();
    Exhaust=FMath::FInterpConstantTo(Exhaust,TargetMain,Dt,TargetMain>Exhaust?4.5:3.3);
    LiftExhaust=FMath::FInterpConstantTo(LiftExhaust,TargetLift,Dt,5.);
    for(int Bank=0;Bank<2;++Bank)
    {
        const double P=Bank?LiftExhaust:Exhaust;
        for(int I=Bank?2:0;I<(Bank?6:2);++I)
        {
            auto* Jet=Jets[I].Get();
            Jet->SetVisibility(P>.012);
            if(P<=.012) continue;
            if(!Glow[Bank])
            {
                Glow[Bank]=Jet->CreateDynamicMaterialInstance(0);
                if(Glow[Bank])
                    for(int J=I+1;J<(Bank?6:2);++J) Jets[J]->SetMaterial(0,Glow[Bank]);
            }
            // The mesh is a metre long at unit scale. Its root fits the 0.50 m nozzle radius.
            const double R=(Bank?.22:.63)*(.66+.34*FMath::Sqrt(P));
            const double Length=Bank?.24+2.45*P:.51+12.2*P;
            Jet->SetRelativeScale3D(FVector(Length,R,R));
        }
        if(Glow[Bank])
        {
            Glow[Bank]->SetScalarParameterValue(TEXT("Power"),P);
            Glow[Bank]->SetScalarParameterValue(TEXT("AmbientAir"),AmbientAir);
        }
    }
    for(auto& Light:JetLights) Light->SetIntensity(1400.*Exhaust*Exhaust);
    LiftLight->SetIntensity(2400.*LiftExhaust*LiftExhaust);
}
