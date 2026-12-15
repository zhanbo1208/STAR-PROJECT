#include "SurveyMode.h"
#include "SurveyTitleScene.h"
#include "MeridianBerth.h"
#include "StationCity.h"
#include "SurveyFieldMap.h"
#include "SurveyFreight.h"
#include "SurveyOrbitalStation.h"
#include "StationResidence.h"
#include "MeridianCommsArray.h"
#include "SurveyOrbitSystem.h"
#include "MeridianStationMesh.h"
#include "MeridianHabitat.h"
#include "SurveyVessel.h"
#include "SurveyLaunch.h"
#include "Widgets/Text/STextBlock.h"
#include "SurveyAtmosphereModel.h"
#include "SurveySettlement.h"
#include "SurveyPort.h"
#include "SurveyRover.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "SurveyTerrain.h"
#include "CollisionQueryParams.h"
#include "SurveyWorld.h"
#include "SurveyWalk.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "Misc/ScopeExit.h"
#include "Misc/App.h"
#include "ProceduralMeshComponent.h"

namespace
{
constexpr double EyeHeight = 175.;
constexpr double ShipHeight = 220.;
struct FMotionKeys
{
    explicit FMotionKeys(const APlayerController& PC)
    {
        const FVector Positive(PC.IsInputKeyDown(EKeys::W),PC.IsInputKeyDown(EKeys::D),PC.IsInputKeyDown(EKeys::SpaceBar));
        const FVector Negative(PC.IsInputKeyDown(EKeys::S),PC.IsInputKeyDown(EKeys::A),PC.IsInputKeyDown(EKeys::LeftControl));
        Direction=Positive-Negative;
        Opposed=Positive*Negative;
    }
    FVector Direction,Opposed;
};
FVector SurfaceHeading(FVector Forward,FVector Right,FVector Up)
{
    FVector Level=FVector::VectorPlaneProject(Forward,Up);
    if(Level.SizeSquared()<FMath::Square(.03))Level=Right^Up;
    return FRotationMatrix::MakeFromZX(Up,Level).GetUnitAxis(EAxis::X);
}
FVector Surface(const FVector& Direction, double Height)
{
    return Direction.GetSafeNormal() * (SurveyTerrain::GroundRadius(Direction) + Height);
}

// Standing height includes climbable ledges below the feet. Head-high rock walls
// are handled by the body sweep rather than being treated as a new floor.
double WalkingFloor(UWorld* World, const FVector& Eye, double Clearance=EyeHeight)
{
    const FVector Up=Eye.GetSafeNormal();
    const double Ground=SurveyTerrain::GroundRadius(Up);
    const FVector Feet=Eye-Up*Clearance;
    FHitResult Hit;
    if (World->LineTraceSingleByChannel(Hit,Feet+Up*32.,Up*(Ground-3.),ECC_GameTraceChannel1)
        && FVector::DotProduct(Hit.ImpactNormal,Up)>.55)
        return FMath::Max(Ground,Hit.ImpactPoint.Size());
    // On a convex edge the body can contact a sloping face while the short
    // foot probe starts inside it. Restore standing height before handling input.
    if (Clearance==EyeHeight && Feet.Size()>Ground+1. &&
        World->OverlapBlockingTestByChannel(Eye-Up*66.,FQuat::FindBetweenNormals(FVector::ZAxisVector,Up),
            ECC_GameTraceChannel1,FCollisionShape::MakeCapsule(32.f,75.f)) &&
        World->LineTraceSingleByChannel(Hit,Eye,Feet-Up*4.,ECC_GameTraceChannel1) &&
        !Hit.bStartPenetrating && FVector::DotProduct(Hit.ImpactNormal,Up)>.55)
        return FMath::Max(Ground,Hit.ImpactPoint.Size());
    return Ground;
}

// Sample the middle of each skid sole in the vessel's actual pose.
struct FSkidContact
{
    double MinGap=DBL_MAX, MaxGap=-DBL_MAX;
    bool Aligned=false;
};

FSkidContact SampleSkids(UWorld* World,const FVector& Center,const FQuat& Frame,bool IsLaunch)
{
    FSkidContact Contact;
    FVector Ground[4];
    for(int Index=0;Index<4;++Index)
    {
        const FVector Pad=IsLaunch?ASurveyLaunch::Foot(Index):FVector(Index<2?-575.5:284.5,Index%2?119.:-119.,-ShipHeight);
        const FVector Sole=Center+Frame.RotateVector(Pad);
        const FVector Up=Sole.GetSafeNormal();
        const double Radius=WalkingFloor(World,Sole+Up*180.,0.);
        Ground[Index]=Up*Radius;
        const double Gap=Sole.Size()-Radius;
        Contact.MinGap=FMath::Min(Contact.MinGap,Gap);
        Contact.MaxGap=FMath::Max(Contact.MaxGap,Gap);
    }
    const FVector Along=(Ground[2]-Ground[0])+(Ground[3]-Ground[1]);
    const FVector Across=(Ground[1]-Ground[0])+(Ground[3]-Ground[2]);
    FVector Normal=FVector::CrossProduct(Along,Across).GetSafeNormal();
    if(Normal.Dot(Center)<0.) Normal=-Normal;
    Contact.Aligned=Frame.GetUpVector().Dot(Normal)>=FMath::Cos(FMath::DegreesToRadians(2.))
        && Contact.MaxGap-Contact.MinGap<=8.;
    return Contact;
}

FVector SweepHull(UWorld* World,const FVector& Start,const FVector& End,ECollisionChannel Channel=ECC_GameTraceChannel1,const AActor* Ignore=nullptr)
{
    const FCollisionShape Shape=FCollisionShape::MakeSphere(160.f);
    FHitResult Hit;
    const FVector Delta=End-Start;
    const FQuat Rotation=FQuat::Identity;
    FCollisionQueryParams Params;
    if(Ignore)Params.AddIgnoredActor(Ignore);
    if (Delta.IsNearlyZero() || !World->SweepSingleByChannel(Hit,Start,End,Rotation,Channel,Shape,Params))
        return End;
    if (Hit.bStartPenetrating && Hit.PenetrationDepth > 0.)
    {
        const FVector Resolved = Start + Hit.Normal * (Hit.PenetrationDepth + 1.);
        FHitResult Retry;
        if (!World->SweepSingleByChannel(Retry,Resolved,Resolved+Delta,Rotation,Channel,Shape,Params))
            return Resolved + Delta;
        return Resolved;
    }
    const FVector Contact=Start+Delta*FMath::Max(0.,double(Hit.Time)-.002);
    const FVector Remaining=End-Contact;
    const FVector Slide=Remaining-FMath::Min(0.,FVector::DotProduct(Remaining,Hit.Normal))*Hit.Normal;
    if (!Slide.IsNearlyZero() && !World->SweepSingleByChannel(Hit,Contact,Contact+Slide,Rotation,Channel,Shape,Params))
        return Contact+Slide;
    return Contact;
}

AActor* MakeBody(UWorld* World)
{
    auto* Body = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Body);
    Body->SetRootComponent(Root);
    Root->RegisterComponent();
    return Body;
}



}

ASurveyMode::ASurveyMode()
{
    DefaultPawnClass = ASurveyPawn::StaticClass();
    HUDClass = ASurveyHUD::StaticClass();
}
AActor* ASurveyMode::ChoosePlayerStart_Implementation(AController* Player)
{
    if (auto* Existing = Super::ChoosePlayerStart_Implementation(Player)) return Existing;
    return GetWorld()->SpawnActor<APlayerStart>(Surface(FVector::XAxisVector,EyeHeight),FRotator::ZeroRotator);
}
void ASurveyMode::StartPlay()
{
    if (!TActorIterator<ASurveyPlanet>(GetWorld()))
        GetWorld()->SpawnActor<ASurveyPlanet>();
    if (!TActorIterator<ASurveyStar>(GetWorld()))
        GetWorld()->SpawnActor<ASurveyStar>(ASurveyStar::InitialPosition(), FRotator::ZeroRotator);
    TActorIterator<ASurveyPort> Ports(GetWorld());
    if (Ports) {
        ASurveySettlement::InstallSites(GetWorld(), **Ports);
        TActorIterator<ASurveyOrbitalStation> Existing(GetWorld());
        auto* Station = Existing ? *Existing : GetWorld()->SpawnActor<ASurveyOrbitalStation>();
        if (Station) Station->InitializeOrbit(**Ports);
    }
    auto* System=GetWorld()->SpawnActor<ASurveyOrbitSystem>();
    if(System&&System->LoadAtlas())AMeridianCommsArray::Deploy(GetWorld(),*System);
    else UE_LOG(LogTemp,Error,TEXT("Could not initialize the orbital atlas"));
    Super::StartPlay();
}

ASurveyPawn::ASurveyPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    // Resolve movement against this frame's port and collision geometry before UE samples the camera.
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Body")));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    Camera->SetupAttachment(RootComponent);
}
void ASurveyPawn::BeginPlay()
{
    Super::BeginPlay();
    ShipModel=SurveyFlight::FShipModel::Load();
    TActorIterator<ASurveyOrbitalStation> Stations(GetWorld());
    // Publish the wheel and the car before carrying the walker and evaluating the camera.
    if(Stations) { OrbitalStation=*Stations; AddTickPrerequisiteActor(OrbitalStation); }
    if(TActorIterator<ASurveyOrbitSystem> Systems(GetWorld());Systems&&Systems->Meridian()!=INDEX_NONE)
    {OrbitSystem=*Systems;AddTickPrerequisiteActor(OrbitSystem);}
    for(TActorIterator<AMeridianCommsArray> Arrays(GetWorld());Arrays;++Arrays)
    {
        if(Arrays->Elements().Id==AMeridianCommsArray::AtlasId)CommsArray=*Arrays;
        if(OrbitSystem)ArrayActors.Add(OrbitSystem->Find(Arrays->Elements().Id),*Arrays);
        AddTickPrerequisiteActor(*Arrays);
    }
    Profile=TEXT("MeridianJournal");
    const FString Cmd=FCommandLine::Get();
    FString TestProfile;
    const bool HasTestProfile=FParse::Value(*Cmd,TEXT("SurveyTestProfile="),TestProfile) && !TestProfile.IsEmpty()
        && TestProfile.Len()<48 && TestProfile==FPaths::MakeValidFileName(TestProfile);
    const bool Automation = Cmd.Contains(TEXT("Automation RunTests"));
    bCheckpointEnabled = (!Automation && GetWorld()->WorldType != EWorldType::PIE) || HasTestProfile;
    bTitlePending = !Automation || FParse::Param(*Cmd, TEXT("TitleEvidence"));
    if(HasTestProfile) Profile=TEXT("SurveyTest_")+TestProfile;
    NextSave=30.;
    if(auto* Viewport=GetWorld()->GetGameViewport())
        Viewport->OnCloseRequested().AddWeakLambda(this,[this](FViewport*){WriteCheckpoint();});
    SetActorLocation(Surface(FVector::XAxisVector,EyeHeight+33.));
    TActorIterator<ASurveyPort> Ports(GetWorld());
    if(Ports){Port=*Ports;AddTickPrerequisiteActor(Port);}
    TActorIterator<ASurveyFreight> Networks(GetWorld());
    Freight=Networks ? *Networks : GetWorld()->SpawnActor<ASurveyFreight>();
    if(Freight) Freight->Initialize();
    for (TActorIterator<ASurveySettlement> Site(GetWorld()); Site; ++Site)
    {
        if (Site->IsQuarry()) Quarry = *Site;
        else Exchange = *Site;
    }
    BuildQuantumBeacons();
    AssembleVessel(false);
    Ship->SetActorLocation(Surface(FVector(SurveyTerrain::MeanRadius,775,0),ShipHeight+33.));
    if(Port){
        const FVector Stand=Port->PadPosition(0),Up=Stand.GetSafeNormal();
        Ship->SetActorLocation(Stand+Up*ShipHeight);
        SetActorLocation(Stand+Up*EyeHeight+FVector::CrossProduct(Up,Heading).GetSafeNormal()*-460.+Heading*220.);
    }
    if(!Port) SetActorLocation(Surface(ShipPosition()+FVector::CrossProduct(ShipPosition().GetSafeNormal(),Heading).GetSafeNormal()*-460.+Heading*220.,EyeHeight));
    Ship->SetActorRotation(FRotationMatrix::MakeFromZX(Ship->GetActorLocation().GetSafeNormal(),Heading).Rotator());
    if (Port)
    {
        // The south wall of Hangar 01 is 49 m from its centre. Park on the
        // outdoor ground beyond it, clear of the ship and its approach.
        const FVector GroundDir = (Port->PadPosition(0) - Port->GetActorRightVector() * 8500.).GetSafeNormal();
        const FVector Ground = GroundDir * SurveyTerrain::GroundRadius(GroundDir);
        Rover = GetWorld()->SpawnActor<ASurveyRover>();
        if (Rover && !Rover->ParkNear(Ground, Port->GetActorForwardVector(), *this))
        {
            Rover->Destroy();
            Rover = nullptr;
            UE_LOG(LogTemp, Warning, TEXT("TR-06 could not find clear ground outside Hangar 01."));
        }
    }
    RefreshSkidContact();
    ParkOtherVessel(1);
}

void ASurveyPawn::AssembleVessel(bool UseLaunch)
{
    // The original ship owns the procedural gear arrays for its entire lifetime.
    // Only one hull drives the pilot camera and the cockpit displays at a time.
    if(!Ship)
    {
        Ship=MakeBody(GetWorld());
        SurveyVessel::Build(*Ship,LadderStages,HatchDoor,HatchArmour,Wings,LandingSkids,ForwardSkidBraces);
        auto* Second=GetWorld()->SpawnActor<ASurveyLaunch>();
        if(Second)
        {
            Second->Assemble();
            ParkedShip=Second;
        }
    }
    if(UseLaunch!=IsSurveyLaunch() && ParkedShip)
    {
        Camera->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::KeepWorldTransform);
        bHatchOpen=bWingsExtended=false;
        AccessPose=WingDeployment=0.f;
        UpdateVesselMechanisms(0.f);
        PositionLandingGear(0.);
        for(auto* Screen:TInlineComponentArray<UWidgetComponent*>(Ship))
        {
            Screen->SetVisibility(false);
            Screen->SetComponentTickEnabled(false);
        }
        Swap(Ship,ParkedShip);
        Launch=Cast<ASurveyLaunch>(Ship.Get());
    }
    GearStow=-1.; DeckStatus=EDeckStatus::Offline;
    bHatchOpen=bWingsExtended=false;
    AccessPose=WingDeployment=0.f;
    TInlineComponentArray<UWidgetComponent*> Screens(Ship);
    if(Screens.IsEmpty())InstallCockpitProjection();
    for(auto* Screen:Screens)
    {
        Screen->SetVisibility(true);
        Screen->SetComponentTickEnabled(true);
    }
    UpdateVesselMechanisms(0.f);
}

int32 ASurveyPawn::CurrentHangar() const
{
    if(!Port || !Ship)return INDEX_NONE;
    for(int I=0; I<ASurveyPort::HangarCount; ++I)
        if(FVector::DistSquared(ShipPosition(),Port->PadPosition(I))<FMath::Square(1800.))return I;
    return INDEX_NONE;
}

void ASurveyPawn::ParkOtherVessel(int32 Index)
{
    if(!ParkedShip)return;
    bParkedHatchOpen=false;
    ApplyHatchPose(Cast<ASurveyLaunch>(ParkedShip.Get()),0.f,false);
    ParkedShip->SetActorHiddenInGame(!Port);
    ParkedShip->SetActorEnableCollision(Port!=nullptr);
    if(!Port)return;
    // Old saves can have either ship on either stand. Never materialize a
    // second hull through the saved ship, including an off-centre landing.
    if(Index<0 || Index>=ASurveyPort::HangarCount)Index=IsSurveyLaunch()?0:1;
    if(FVector::DistSquared(ShipPosition(),Port->PadPosition(Index))<FMath::Square(3200.))
        Index=Index==0?1:0;
    ParkedHangar=Index;
    const FVector Pad=Port->PadPosition(Index), Up=Port->GetActorUpVector();
    const FQuat Frame=FRotationMatrix::MakeFromZX(Up,Port->GetActorForwardVector()).ToQuat();
    FVector Center=Pad+Up*ShipHeight;
    const auto Contact=SampleSkids(GetWorld(),Center,Frame,!IsSurveyLaunch());
    if(Contact.Aligned && FMath::Abs(Contact.MinGap)<8.)Center-=Up*Contact.MinGap;
    ParkedShip->SetActorLocationAndRotation(Center,Frame);
}

bool ASurveyPawn::AtParkedDoor() const
{
    if(!ParkedShip || ParkedShip->IsHidden())return false;
    const auto& Other=IsSurveyLaunch()?SurveyVessel::Original:SurveyVessel::Launch;
    return Other.NearExteriorDoor(ParkedShip->GetActorTransform().InverseTransformPosition(GetActorLocation()));
}

void ASurveyPawn::FocusNearbyVessel()
{
    // A walker interacts with the hull at the hatch. Do not move either ship
    // or the pilot, even when the previous landing was outside the airport.
    if(bFlying || bInCabin || bRiding || bDrivingRover || WheelRegion!=INDEX_NONE ||
       TravelTarget!=INDEX_NONE || LiftBank!=INDEX_NONE || ClampedPort!=INDEX_NONE ||
       !IsShipLanded() || !AtParkedDoor())return;
    ParkedHangar=CurrentHangar();
    const bool PreviousOpen=bHatchOpen,NextOpen=bParkedHatchOpen;
    AssembleVessel(!IsSurveyLaunch());
    bParkedHatchOpen=PreviousOpen;
    ApplyHatchPose(Cast<ASurveyLaunch>(ParkedShip.Get()),PreviousOpen?FullTravel:0.f,false);
    bHatchOpen=NextOpen;
    AccessPose=NextOpen?FullTravel:0.f;
    UpdateVesselMechanisms(0.f);
    HullVelocity=TurnRatesRadS=FVector::ZeroVector;
    MouseCue=FVector2D::ZeroVector;
    RollRate=MouseBank=FlightSpeedMS=0.;
    RefreshSkidContact(true);
}

double ASurveyPawn::Altitude() const
{
    return GroundClearanceAt(GetActorLocation());
}
FVector ASurveyPawn::PlanetCenterAt(FVector Point) const
{
    return OrbitSystem?OrbitSystem->Position(OrbitSystem->NearestPlanet(Point),OrbitSystem->Seconds()):FVector::ZeroVector;
}
double ASurveyPawn::GroundClearanceAt(FVector Point) const
{
    return OrbitSystem?OrbitSystem->HeightCm(Point,OrbitSystem->NearestPlanet(Point)):Point.Size()-SurveyTerrain::GroundRadius(Point);
}
SurveyAtmosphere::FSample ASurveyPawn::ExteriorSample(FVector Point) const
{
    return EnvironmentAt(Point).Air;
}
void ASurveyPawn::CarryOrbitFrame(double Before,double Now)
{
    if(!Ship || !OrbitSystem)return;
    auto Offset=[&](FVector Point) {
        const int Planet=OrbitSystem->NearestPlanetAt(Point,Before);
        if(Planet==INDEX_NONE)return FVector::ZeroVector;
        if(Planet==OrbitSystem->Meridian())return FVector::ZeroVector;
        const FVector Center=OrbitSystem->Position(Planet,Before);
        const double Range=(OrbitSystem->Orbits()[Planet].RadiusKm+60000.)*1.e5;
        return FVector::DistSquared(Point,Center)<Range*Range?OrbitSystem->Position(Planet,Now)-Center:FVector::ZeroVector;
    };
    const FVector ShipOffset=DrivePhase==EQuantumPhase::Travelling?FVector::ZeroVector:Offset(ShipPosition());
    const FVector PersonOffset=bFlying || bInCabin?ShipOffset:Offset(GetActorLocation());
    if(ParkedShip)
    {
        const FVector OtherOffset=Offset(ParkedShip->GetActorLocation());
        if(!OtherOffset.IsZero())ParkedShip->AddActorWorldOffset(OtherOffset);
    }
    if(!ShipOffset.IsZero())Ship->AddActorWorldOffset(ShipOffset);
    if(!PersonOffset.IsZero())AddActorWorldOffset(PersonOffset);
}
double ASurveyPawn::SurfaceClearance() const
{
    const FVector P=GetActorLocation();
    if(!PlanetCenterAt(P).IsZero())return GroundClearanceAt(P);
    return P.Size()-WalkingFloor(GetWorld(),P,bFlying?ShipHeight:EyeHeight);
}
void ASurveyPawn::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Reason==EEndPlayReason::Quit || Reason==EEndPlayReason::EndPlayInEditor || Reason==EEndPlayReason::LevelTransition) WriteCheckpoint();
    CloseTitle();
    CloseNavigation();
    if(IsValid(ParkedShip))ParkedShip->Destroy();
    Super::EndPlay(Reason);
}
void ASurveyPawn::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC = Cast<APlayerController>(GetController());
    if (!PC || !Ship) return;
    if (bTitlePending) OpenTitle();
    if (Title)
    {
        Title->Advance(Dt);
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::F8) && PC->GetHUD())PC->GetHUD()->bShowHUD=!PC->GetHUD()->bShowHUD;
    UpdateVesselMechanisms(Dt);
    if(Launch) Launch->UpdateInstruments(*this,*PC,Dt);
    if(bFirstTick){bFirstTick=false;ContinueCheckpoint();}
    if(Freight)
    {
        Freight->Stream(GetActorLocation(),ShipPosition());
        Freight->AdvanceAirlocks(GetActorLocation(),Dt);
    }
    const bool Controls=!NavigationPanel.IsValid();
    if (IsValid(Freight) && Delivery.Get().Schema == 0) Delivery.Initialize(Freight->Sites());
    const double RealSeconds = FApp::GetDeltaTime();
    // The flight model keeps a hard-docked ship off the landing gear.
    // For freight accounting a latched vessel is parked, even while the pilot walks away.
    const bool ParkedAtStart = IsShipLanded() || ClampedPort != INDEX_NONE;
    const bool DockControlAtStart = AutoPort != INDEX_NONE || bReleasing;
    if (!Controls && (bFlying || bDrivingRover))
    {
        Delivery.Observe(Dt, RealSeconds, false, 0., false, false, false, ParkedAtStart);
        return;
    }
    if(Controls)FocusNearbyVessel();
    const FVector VelocityAtStart = HullVelocity;
    const EQuantumPhase PhaseAtStart = DrivePhase;
    const bool Restoring = Controls && PC->WasInputKeyJustPressed(EKeys::F9);
    bool QuantumMotion = false;
    double ManualKm = 0.;
    const float SimulationSeconds = Dt;
    ON_SCOPE_EXIT
    {
        if (!Restoring)
        {
            const bool Parked = IsShipLanded() || ClampedPort != INDEX_NONE;
            const bool Operating = !ParkedAtStart || !Parked;
            const bool Jump = PhaseAtStart != EQuantumPhase::Travelling && DrivePhase == EQuantumPhase::Travelling;
            Delivery.Observe(SimulationSeconds, RealSeconds, Operating, ManualKm, QuantumMotion, Jump,
                Jump && DriveRoute.IsTransfer(), Parked, DeckStatus == EDeckStatus::Landing,
                DeckStatus == EDeckStatus::AlignGear || (!ParkedAtStart && IsShipLanded()));
            if (!ParkedAtStart && !Parked && !QuantumMotion && !DockControlAtStart && AutoPort==INDEX_NONE && SimulationSeconds > 0.f)
                Delivery.ObserveCargoAcceleration(SimulationSeconds,
                    FVector::Dist(VelocityAtStart, HullVelocity) * .01 / SimulationSeconds);
        }
    };
    if (bDrivingRover)
    {
        QuantumMotion = TickQuantum(false, false, 0, Dt);
        if (!QuantumMotion) ManualKm = CoastVessel(Dt);
        TickRover(*PC, Dt);
        return;
    }
    if(WheelRegion>0 && IsValid(OrbitalStation) && GetActorLocation().Equals(PublishedStationEye,.05)) {
        if(WheelRegion==1)SyncLocalPassenger();
        if(WestCoach!=INDEX_NONE || WheelRegion==MeridianCity::PassengerRegion)PublishStationEye();
    }
    if(Controls && PC->WasInputKeyJustPressed(EKeys::F10)){OpenDeveloperMenu();return;}
    if(bCheckpointEnabled && GetWorld()->GetTimeSeconds()>=NextSave){NextSave=GetWorld()->GetTimeSeconds()+30.;WriteCheckpoint();}
    FVector P=GetActorLocation();
    const auto LocalBody=EnvironmentAt(P);
    const FVector Center=LocalBody.Frame.OriginCm;
    const bool Away=LocalBody.Body!=ESurveyBodyId::Meridian && LocalBody.Body!=ESurveyBodyId::Unknown;
    FVector Up=(P-Center).GetSafeNormal();
    float Dx,Dy;
    PC->GetInputMouseDelta(Dx,Dy);
    if(bFlying)ReadFlightView(*PC,Dx,Dy);
    // Apply the boom after this tick's flight, quantum travel or berth motion.
    ON_SCOPE_EXIT { if(bFlying)UpdateFlightView(); };
    const FVector2D InputRate=FVector2D(Dx,-Dy)/FMath::Max(Dt,.001f);
    MouseCue=FMath::Lerp(MouseCue,bFlying ? (InputRate*.006).GetClampedToMaxSize(1.) : FVector2D::ZeroVector,1.-FMath::Exp(-Dt*15.));
    const FTransform Hull=Ship->GetActorTransform();
    const FVector LocalEye=Hull.InverseTransformPosition(P);
    const bool NearDoor=Cabin().NearExteriorDoor(LocalEye);
    if(Controls && !bReleasing && AutoPort==INDEX_NONE && PC->WasInputKeyJustPressed(EKeys::H))
    {
        if(bFlying) bHatchOpen=!bHatchOpen;
        else if((NearDoor && Cabin().Side*LocalEye.Y>(Launch?445.:255.)) || (bInCabin && Cabin().AtDoor(LocalEye))) bHatchOpen=false;
    }
    if(!Launch && bFlying && ClampedPort==INDEX_NONE && AutoPort==INDEX_NONE && PC->WasInputKeyJustPressed(EKeys::K) &&
        (DeckStatus!=EDeckStatus::Landed || bWingsExtended))
        bWingsExtended=!bWingsExtended;
    if(bFlying && !QuantumHasControl() && TickDockPilot(*PC,Dt))return;
    const int BeaconCycle=int(PC->WasInputKeyJustPressed(IsFreeLook()?EKeys::PageDown:EKeys::MouseScrollDown))-
        int(PC->WasInputKeyJustPressed(IsFreeLook()?EKeys::PageUp:EKeys::MouseScrollUp));
    const bool InTransit=TickQuantum(bFlying && PC->IsInputKeyDown(EKeys::B),
        bFlying && PC->IsInputKeyDown(IsFreeLook()?EKeys::Enter:EKeys::LeftMouseButton),BeaconCycle,Dt);
    QuantumMotion = InTransit;
    if(bFlying && (PC->WasInputKeyJustPressed(EKeys::X) || PC->WasInputKeyJustPressed(EKeys::F)))
    {
        EnterCabin(Cabin().Aisle);
        return;
    }
    if(bFlying && InTransit) return;
    if(!bFlying)
    {
        if(!InTransit) ManualKm = CoastVessel(Dt);
        if(Port && (LiftBank!=INDEX_NONE || bRiding || TravelTarget!=INDEX_NONE) && TickTransitDeck(*PC,Dt))return;
        const FTransform NewHull=Ship->GetActorTransform();
        if(!bRiding && Cabin().ContainsEye(LocalEye)) {
            if(!bInCabin)BoardCabin(LocalEye,Hull,Dt);
            else SetActorLocation(NewHull.TransformPosition(LocalEye));
            P=GetActorLocation();
        } else bInCabin=false;
        if(!bInCabin && !bRiding && IsValid(OrbitalStation) && TickStationWalk(*PC,Dt))return;
        if(!Controls) {
            if(TravelTarget!=INDEX_NONE)return;
            if(bInCabin)TickCabin(*PC,Dt,0.f,Hull);
            else MovePerson(FVector::ZeroVector,false,Dt,Hull);
            return;
        }
        const auto Field=GravityAt(P,bInCabin?NewHull:Hull);
        const bool CrossingHatch=AccessPose>=FullTravel-.01f && Cabin().InHatchBore(LocalEye);
        Up=Field.Zone==ESurveyGravity::Space || CrossingHatch?GetActorUpVector():Field.Up;
    }
    const bool AimLocked=bFlying && DeckStatus==EDeckStatus::Landed;
    // Read the same hull frame that carries the pilot's camera. In this frame
    // +Y is screen right and +Z is screen up, even when inverted or vertical.
    FQuat FlightFrame=Ship->GetActorQuat();
    double AppliedMouseBank=MouseBank;
    if(bFlying)
    {
        const bool RollRight=PC->IsInputKeyDown(EKeys::E),RollLeft=PC->IsInputKeyDown(EKeys::Q);
        // Keyboard attitude is expressed in hull coordinates, independent of view yaw.
        const FVector Arrows(0.,int(PC->IsInputKeyDown(EKeys::Down))-int(PC->IsInputKeyDown(EKeys::Up)),
            int(PC->IsInputKeyDown(EKeys::Right))-int(PC->IsInputKeyDown(EKeys::Left)));
        const FVector Aim=AimLocked?FVector::ZeroVector:bFreeLook?
            Arrows.GetClampedToMaxSize(1.)*FMath::DegreesToRadians((PC->IsInputKeyDown(EKeys::LeftAlt)?12.:65.)*Dt):
            FVector(0.,-Dy,Dx)*FMath::DegreesToRadians(.45);
        const FVector Turn=SurveyFlight::Turn(ShipModel,Delivery.LoadedKg(),TurnRatesRadS,Aim,
            int(RollRight)-int(RollLeft),RollRight && RollLeft,Dt);
        RollRate=-FMath::RadiansToDegrees(TurnRatesRadS.X);
        double RollDelta=-FMath::RadiansToDegrees(Turn.X);
        if(!AimLocked && Dt>UE_SMALL_NUMBER)
        {
            const FVector AimAxis(0.,Turn.Y,Turn.Z);
            const FVector BeforeUp=FlightFrame.UnrotateVector(Up);
            FlightFrame*=FQuat::MakeFromRotationVector(AimAxis);
            // A diagonal turn can also twist the horizon. Cancel that twist
            // about the new nose, independently of the requested sightline.
            // The horizon is a line (modulo pi) and vanishes at vertical.
            const FVector AfterUp=FlightFrame.UnrotateVector(Up);
            const FVector2D BeforeHorizon(BeforeUp.Z,BeforeUp.Y), AfterHorizon(AfterUp.Z,AfterUp.Y);
            const double HorizonWeight=FMath::SmoothStep(0.,.2,FMath::Min(BeforeHorizon.Size(),AfterHorizon.Size()));
            const double Twist=FMath::Atan2(FVector2D::CrossProduct(AfterHorizon,BeforeHorizon),
                FVector2D::DotProduct(AfterHorizon,BeforeHorizon));
            const double LineTwist=.5*FMath::Atan2(FMath::Sin(2.*Twist),FMath::Cos(2.*Twist));
            FlightFrame*=FQuat(FVector::ForwardVector,HorizonWeight*LineTwist);
            const double NextBank=FMath::Lerp(MouseBank,FMath::Clamp(.25*Dx/Dt,-12.,12.),1.-FMath::Exp(-Dt/.24));
            RollDelta+=NextBank-MouseBank;
            AppliedMouseBank=NextBank;
        }
        FlightFrame*=FQuat(FVector::ForwardVector,FMath::DegreesToRadians(-RollDelta));
        FlightFrame.Normalize();
    }
    else
    {
        Heading=SurfaceHeading(Heading,GetActorRightVector(),Up).RotateAngleAxis(Dx*.16,Up);
        Pitch=FMath::Clamp(Pitch+Dy*.16,-85.,85.);
    }
    if(bInCabin)
    {
        if(PC->WasInputKeyJustPressed(EKeys::F5)) WriteCheckpoint();
        if(PC->WasInputKeyJustPressed(EKeys::F9)){ContinueCheckpoint();return;}
        TickCabin(*PC,Dt,Dx,Hull);
        return;
    }
    if(TravelTarget!=INDEX_NONE){
        AdvanceInteriorTrip(Dt);
        SetActorRotation(FRotationMatrix::MakeFromZX(GetActorLocation().GetSafeNormal(),Heading).Rotator());
        Camera->SetRelativeRotation(FRotator(Pitch,0,0));
        return;
    }
    const bool Use=PC->WasInputKeyJustPressed(EKeys::F);
    const bool UseShip=Use && (bFlying || (!bRiding && NearDoor));
    if (Use && !UseShip && !bFlying && !bRiding && !Away && IsValid(Rover) &&
        P.Size() - WalkingFloor(GetWorld(), P) <= EyeHeight + 12. && Rover->CanBoard(P, *this))
    {
        bDrivingRover = true;
        RoverYaw = RoverPitch = JumpSpeed = VerticalSpeed = 0.;
        RoverExitSide = Rover->GetActorTransform().InverseTransformPosition(P).Y < 0. ? -1. : 1.;
        TickRover(*PC, 0.f);
        return;
    }
    const bool Vent=PC->WasInputKeyJustPressed(EKeys::G);
    if((Use || Vent) && !UseShip && !bFlying && !bInCabin && !bRiding && Freight && Freight->UseAirlock(P,Vent))return;
    if(Use && !UseShip && UseFreightTerminal())return;
    if(Use && !UseShip && Port && !bRiding){
        const int Stop=Port->NearbyInteriorStop(GetActorLocation());
        if(Stop!=INDEX_NONE){if(!UseTransferLift(Stop))OpenTransitPanel(Stop);return;}
    }
    if(PC->WasInputKeyJustPressed(EKeys::N) && !bDockKeyPending && !bDockKeyConsumed){OpenNavigation();return;}
    if(PC->WasInputKeyJustPressed(EKeys::F5) && WriteCheckpoint()) Report(TEXT("Checkpoint saved"));
    if(PC->WasInputKeyJustPressed(EKeys::F9)){if(!ContinueCheckpoint()) Report(TEXT("No valid checkpoint"));return;}
    if(PC->WasInputKeyJustPressed(EKeys::R)) Scan();
    if(Use && !UseShip) UseSurveyDesk();
    if (Vent)
        if (auto* Desk = NearbyDesk()) Desk->SwitchLockerValve();
    if(PC->WasInputKeyJustPressed(EKeys::M)) MarkPosition(FString::Printf(TEXT("Field mark %d"),Marks.Num()+1),GetActorLocation(),TEXT(""));
    // Flight sweeps the whole displacement. Use elapsed time so cruise speed also holds on slow frames.
    if(Port && !bFlying && !bRiding && PC->WasInputKeyJustPressed(EKeys::T)){
        const int Stop=Port->NearbyInteriorStop(P);
        if(Stop!=INDEX_NONE && Port->Stops()[Stop].Network.ToString().StartsWith(TEXT("Metro"))){
            TravelTarget=Port->RequestMetro(Stop);TravelTime=0.;
            if(TravelTarget!=INDEX_NONE)BoardDeck(Port->CoachFrame(TravelTarget),{0,0,191.});
            return;
        }
        bRiding=Port->RequestTrip(Port->NearbyStation(P));
        if(bRiding){BoardDeck(Port->CoachFrame(),{180.,0,191.});return;}
    }
    if(UseShip) bHatchOpen=!bHatchOpen;
    const FMotionKeys Keys(*PC);
    if(!bFlying) {
        MovePerson(Keys.Direction,PC->WasInputKeyJustPressed(EKeys::SpaceBar),Dt,Hull);
        if(Port && !bInCabin && WheelRegion==INDEX_NONE)TryWalkAboard();
        return;
    }
    const FVector PreviousVelocity=HullVelocity;
    const int NearbyPort=ApproachPort();
    const bool Fine=PC->IsInputKeyDown(EKeys::LeftAlt);
    const bool TrimDock=Fine && NearbyPort!=INDEX_NONE &&
        FVector::DistSquared(ShipPosition(),OrbitalStation->GetActorTransform().TransformPosition(MeridianBerth::ShipCentre(NearbyPort,IsSurveyLaunch())))<FMath::Square(1800.);
    const SurveyFlight::FCommand Command{Keys.Direction*(TrimDock?.20:1.),Keys.Opposed,
        PC->IsInputKeyDown(EKeys::LeftShift),Fine};
    MouseBank=AppliedMouseBank;
    ManualKm=FlyVessel(P,FlightFrame,Command,Dt);
    CheckManualCapture(Hull,PreviousVelocity);
}

double ASurveyPawn::FlyVessel(FVector MoveStart,FQuat FlightFrame,const SurveyFlight::FCommand& Command,double Dt)
{
    if(Dt<=0.)return 0.;
#if WITH_DEV_AUTOMATION_TESTS
    static const bool TraceFlight=FParse::Param(FCommandLine::Get(),TEXT("PhysicsTrace"));
    const double Begin=TraceFlight?FPlatformTime::Seconds():0.;
#endif
    const auto Environment=EnvironmentAt(MoveStart);
    const FVector Center=Environment.Frame.OriginCm;
    const bool Away=Environment.Body!=ESurveyBodyId::Meridian && Environment.Body!=ESurveyBodyId::Unknown;
    const double BodyRadius=(MoveStart-Center).Size()-Environment.DatumM*100.;
    const double CargoKg=Delivery.LoadedKg();
    const auto Motion=SurveyFlight::Integrate(ShipModel,CargoKg,Environment,FlightFrame,HullVelocity*.01,Command,Dt);
    const FVector Delta=100.*Motion.TravelM;
    HullVelocity=100.*Motion.VelocityMS;
    FVector P=SweepHull(GetWorld(),MoveStart,MoveStart+Delta);
    if(ParkedShip && FVector::DistSquared(ParkedShip->GetActorLocation(),
        FMath::ClosestPointOnSegment(ParkedShip->GetActorLocation(),MoveStart,P))<FMath::Square(1800.))
        P=SweepHull(GetWorld(),MoveStart,P,ECC_GameTraceChannel2,Ship);
    // Probe from the previous foot height as well as the destination so a fast descent
    // cannot start the support trace inside a slab and skip its upper face.
    const double R=(P-Center).Size();
    const FVector Radial=(P-Center).GetSafeNormal(),Probe=Center+Radial*FMath::Max(R,(MoveStart-Center).Size());
    const double Support=Away?BodyRadius:WalkingFloor(GetWorld(),Probe,ShipHeight);
    FSkidContact Skids;
    // Project the tilted hull envelope onto the surface normal. Move the
    // ship clear of the pad while preserving the pilot's requested aim.
    const FVector LocalUp=FlightFrame.UnrotateVector(Radial);
    double RequiredHeight=Launch?Launch->SupportHeight(LocalUp):950.*FMath::Abs(LocalUp.X)+292.*FMath::Abs(LocalUp.Y)
        +FMath::Max(ShipHeight*LocalUp.Z,-230.*LocalUp.Z);
    if(!Launch && R-Support<2200.)
    {
        for(const auto& Foil:Wings)
        {
            if(!Foil->GetStaticMesh()) continue;
            const auto& Mount=Foil->GetRelativeTransform();
            const FVector N=Mount.InverseTransformVectorNoScale(LocalUp);
            const FBox Box=Foil->GetStaticMesh()->GetBoundingBox();
            const double Bottom=LocalUp.Dot(Mount.TransformPosition(Box.GetCenter()))-N.GetAbs().Dot(Box.GetExtent());
            RequiredHeight=FMath::Max(RequiredHeight,-Bottom);
        }
    }
    if(Away && R-Support<1500. && LocalUp.Z>=FMath::Cos(FMath::DegreesToRadians(2.)))
    {
        Skids.Aligned=true;
        Skids.MinGap=Skids.MaxGap=R-Support-ShipHeight;
        RequiredHeight=ShipHeight;
    }
    if(!Away&&R-Support<1500.)
    {
        Skids=SampleSkids(GetWorld(),P,FlightFrame,IsSurveyLaunch());
        if(Skids.Aligned)
            RequiredHeight=FMath::Max(110.,R-Support-Skids.MinGap);
    }
    const double SupportLift=FMath::Max(0.,Support+RequiredHeight-R);
    if (R <= Support+RequiredHeight)
    {
        P = Center+Radial*(Support+RequiredHeight);
        JumpSpeed = 0;
    }
    const bool LandedOnSkids=Skids.Aligned && Skids.MinGap+SupportLift<=2. && Skids.MaxGap+SupportLift<=8.;
    if(LandedOnSkids && IsValid(OrbitalStation)) {
        using namespace MeridianStation;
        const FTransform& Deck=OrbitalStation->GetActorTransform();
        FVector Local=Deck.InverseTransformPosition(P);
        // All four probes have found support. Settle the small residual cant
        // onto the planar berth, keeping yaw and the pilot's horizontal position.
        if(FVector2D(Local.X-PadCenterX*100.,Local.Y-PadCenterY*100.).SizeSquared()<FMath::Square(3200.) &&
            FMath::Abs(Local.Z-DeckZ*100.-ShipHeight)<32.) {
            Local.Z=DeckZ*100.+ShipHeight;
            P=Deck.TransformPosition(Local);
            FlightFrame=FRotationMatrix::MakeFromZX(Deck.GetUnitAxis(EAxis::Z),FlightFrame.GetForwardVector()).ToQuat();
            MouseBank=0.;
        }
    }
    FlightSpeedMS=FVector::Dist(P,MoveStart)/(100.*FMath::Max(Dt,.0001f));
    if(bFlying)VerticalSpeed=((P-Center).Size()-(MoveStart-Center).Size())/(100.*Dt);
    // Publish the same integrated body frame to both the seat and hull.
    if(bFlying)SetActorLocationAndRotation(P,FlightFrame);
    const FVector Blocked=Delta-(P-MoveStart);
    if(!Blocked.IsNearlyZero(.05))
    {
        const FVector N=Blocked.GetSafeNormal();
        HullVelocity-=N*FMath::Max(0.,HullVelocity.Dot(N));
    }
    Ship->SetActorLocationAndRotation(P,FlightFrame);
    const double Gap=(P-Center).Size()-Support-RequiredHeight;
    PositionLandingGear(Gap);
    const bool Approaching=Gap<3000. && (VerticalSpeed<-.01 || (DeckStatus==EDeckStatus::Landing && VerticalSpeed<=.01));
    if(LandedOnSkids)
        SetDeckStatus(EDeckStatus::Landed);
    else if(Gap<=2.) SetDeckStatus(EDeckStatus::AlignGear);
    else SetDeckStatus(Approaching ? EDeckStatus::Landing : EDeckStatus::Flight);
#if WITH_DEV_AUTOMATION_TESTS
    if(TraceFlight) {
        const double Elapsed=1.e6*(FPlatformTime::Seconds()-Begin);
        const auto* Job=Delivery.Find(TEXT("SP-0001"));
        const double Condition=Job && !Job->Cargo.IsEmpty()?Job->Cargo[0].Condition:1.;
        UE_LOG(LogTemp,Display,TEXT("PHYSICS_FRAME,%llu,%.8f,%.9f,%d,%d,%d,%d,%d,%.6f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.9f,%lld,%.4f"),
            uint64(GFrameCounter),Environment.Seconds,Dt,int(Environment.Body),int(DeckStatus),int(bFlying),int(Command.Boost),int(Command.Precision),
            Environment.DatumM,Command.Direction.X,Command.Direction.Y,Command.Direction.Z,Command.Opposed.X,Command.Opposed.Y,Command.Opposed.Z,
            P.X,P.Y,P.Z,HullVelocity.X,HullVelocity.Y,HullVelocity.Z,Blocked.X,Blocked.Y,Blocked.Z,
            Motion.ThrustN.X,Motion.ThrustN.Y,Motion.ThrustN.Z,Motion.GravityN.X,Motion.GravityN.Y,Motion.GravityN.Z,
            Motion.DragN.X,Motion.DragN.Y,Motion.DragN.Z,ShipModel.Mass(CargoKg),Condition,Delivery.Get().Balance,Elapsed);
    }
#endif
    return FVector::Dist(P,MoveStart)*1.e-5;
}
ASurveySettlement* ASurveyPawn::NearbyDesk() const
{
    if (bFlying || bRiding) return nullptr;
    const FVector P = GetActorLocation();
    for (ASurveySettlement* Site : {Exchange.Get(), Quarry.Get()})
        if (Site && FVector::DistSquared(P, Site->ServicePoint()) <= FMath::Square(220.)) return Site;
    return nullptr;
}

void ASurveyPawn::RefreshSkidContact(bool RestoreParked)
{
    FSkidContact Contact=SampleSkids(GetWorld(),ShipPosition(),Ship->GetActorQuat(),IsSurveyLaunch());
    // RestoreFix traces below the hull centre. A landed vessel may have had the
    // aft skid touching first on a gently canted approach to a level freight berth.
    if(RestoreParked && Contact.Aligned && FMath::Abs(Contact.MinGap)<=8. && Contact.MaxGap-Contact.MinGap<=8.){
        const FVector Rest=ShipPosition()-ShipPosition().GetSafeNormal()*Contact.MinGap;
        Ship->SetActorLocation(Rest);
        if(bFlying)SetActorLocation(Rest);
        Contact=SampleSkids(GetWorld(),Rest,Ship->GetActorQuat(),IsSurveyLaunch());
    }
    const bool Landed=Contact.Aligned && FMath::Abs(Contact.MinGap)<=2. && Contact.MaxGap<=8.;
    SetDeckStatus(Landed ? EDeckStatus::Landed : EDeckStatus::Flight);
    PositionLandingGear(Contact.MinGap);

}

void ASurveyPawn::SetDeckStatus(EDeckStatus Status)
{
    if(DeckStatus==Status) return;
    DeckStatus=Status;
    const TCHAR* Message=TEXT("");
    FLinearColor Ink=FColor(158,224,247);
    switch(Status)
    {
    case EDeckStatus::Offline: break;
    case EDeckStatus::AlignGear:
        Message=TEXT("ALIGN GEAR");
        Ink=FColor(255,198,99);
        break;
    case EDeckStatus::Landing:
        Message=TEXT("LANDING\nSLOW DESCENT");
        Ink=FColor(255,198,99);
        break;
    case EDeckStatus::Landed:
        Message=TEXT("LANDED\nAIM LOCKED");
        Ink=FColor(153,255,201);
        break;
    case EDeckStatus::Flight:
        Message=TEXT("FLIGHT");
        break;
    }
    if(Launch || !LandingLabel)return;
    LandingLabel->SetText(FText::FromString(Message));
    LandingLabel->SetColorAndOpacity(Ink);
}

void ASurveyPawn::PositionLandingGear(double Clearance)
{
    const double Stow=FMath::SmoothStep(240.,1800.,Clearance);
    if(FMath::IsNearlyEqual(GearStow,Stow,.0001)) return;
    GearStow=Stow;
    if(Launch) Launch->SetGear(Stow);
    else SurveyVessel::SetLandingGearPose(LandingSkids,ForwardSkidBraces,Stow);
}

namespace
{
FVector ArmourOffset(double Travel,double ShellTravel)
{
    const double Skin=FMath::SmoothStep(0.,ShellTravel,Travel);
    return FVector(-289.*Skin,-38.*FMath::SmoothStep(0.,.26,Skin),0.);
}
}

void ASurveyPawn::ApplyHatchPose(ASurveyLaunch* Craft,float Next,bool Docked)
{
    if(Craft){Craft->SetAccess(Next/FullTravel,Docked);return;}
    HatchArmour->SetRelativeLocation(ArmourOffset(Next,ShellTravel));
    const double Inner=FMath::Clamp(double(Next-ShellTravel),0.,1.);
    const double Open=FMath::SmoothStep(0.,.52,Inner);
    HatchDoor->SetRelativeLocation(FVector(-210.*Open,18.*FMath::SmoothStep(0.,.16,Inner)+51.*Open,0.));
    HatchDoor->SetVisibility(Open<.999,true);
    HatchDoor->SetCollisionEnabled(Open<.999 ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    const double Extension=!Docked?FMath::SmoothStep(.38,1.,Inner):0.;
    for(int Stage=0;Stage<LadderStages.Num();++Stage)
    {
        auto* Step=LadderStages[Stage].Get();
        Step->SetVisibility(Extension>.005);
        Step->SetRelativeLocation(FVector(0,17.+Stage*21.,10.+Stage*28.)*(1.-Extension));
        Step->SetCollisionEnabled(Extension>.98 ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    }
}

void ASurveyPawn::UpdateVesselMechanisms(float Dt)
{
    const FVector Eye=Ship->GetActorTransform().InverseTransformPosition(GetActorLocation());
    const bool AtDoorHeight=Eye.Z>-112. && Eye.Z<145.;
    const bool InThreshold=AtDoorHeight && FMath::Abs(Eye.X-220.)<65. && Eye.Y< -91. && Eye.Y> -257.;
    float Next=FMath::FInterpConstantTo(AccessPose,bHatchOpen?FullTravel:0.f,Dt,.65f);
    if(Launch)
    {
        if(!bFlying && Next<AccessPose && Eye.Y>84. && Eye.Y<445. && FMath::Abs(Eye.X-Cabin().DoorX)<78. &&
            Eye.Z>-82. && Eye.Z<190.) Next=AccessPose;
        if(Next!=AccessPose || Dt==0.f)ApplyHatchPose(Launch,Next,ClampedPort!=INDEX_NONE);
        AccessPose=Next;
    }
    else if(!bFlying && Next<AccessPose)
    {
        if(InThreshold) Next=AccessPose;
        else if(AtDoorHeight && Next<ShellTravel)
        {
            // Both end positions bound this frame's swept armour, including reversals.
            const FVector Ahead=ArmourOffset(Next,ShellTravel),Behind=ArmourOffset(AccessPose,ShellTravel);
            const double PanelX=FMath::Clamp(Eye.X-Ahead.X-32.,95.,349.);
            const double PanelWidth=PanelX<210.?FMath::GetMappedRangeValueClamped(FVector2D(95,210),FVector2D(341,316),PanelX):
                FMath::GetMappedRangeValueClamped(FVector2D(210,349),FVector2D(316,220),PanelX);
            if(Eye.X>Behind.X+62. && Eye.X<Ahead.X+382. && Eye.Y< -112. && Eye.Y>Behind.Y-PanelWidth-32.)
                Next=AccessPose;
        }
    }
    if(!Launch && (Next!=AccessPose || Dt==0.f))
    {
        AccessPose=Next;
        ApplyHatchPose(nullptr,Next,ClampedPort!=INDEX_NONE);
    }
    if(ClampedPort!=INDEX_NONE && OrbitalStation)
        OrbitalStation->SetBerthedVessel(bReleasing && AccessPose==0.f?INDEX_NONE:ClampedPort,!bReleasing && AccessPose>=FullTravel-.01f);
    const float Span=FMath::FInterpConstantTo(WingDeployment,bWingsExtended?1.f:0.f,Dt,.52f);
    if(!Launch && (Span!=WingDeployment || Dt==0.f))
    {
        WingDeployment=Span;
        for(int I=0;I<Wings.Num();++I)
            Wings[I]->SetRelativeTransform(SurveyVessel::WingPose(I,FMath::SmoothStep(0.,1.,double(Span))));
    }
}

FVector ASurveyPawn::ShipLevelHeading() const
{
    const FVector Up=(ShipPosition()-PlanetCenterAt(ShipPosition())).GetSafeNormal();
    const FVector Nose=Ship->GetActorForwardVector();
    if(FMath::Abs(Nose.Dot(Up))>.9)
        return FVector::CrossProduct(Ship->GetActorRightVector(),Up).GetSafeNormal();
    return FVector::VectorPlaneProject(Nose,Up).GetSafeNormal();
}

void ASurveyPawn::UpdateViewMount()
{
    bExternalView=bFreeLook=false;
    LookYaw=LookPitch=0.;
    // The glass, instruments and seated eye all inherit a single hull transform.
    USceneComponent* Mount=bFlying ? Ship->GetRootComponent() : GetRootComponent();
    Camera->AttachToComponent(Mount,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    Camera->SetRelativeLocationAndRotation(bFlying ? Cabin().Seat : FVector::ZeroVector,
        bFlying ? FRotator::ZeroRotator : FRotator(Pitch,0.,0.));
}

double ASurveyPawn::CoastVessel(double Dt)
{
    if(ClampedPort!=INDEX_NONE)return 0.;
    if(IsShipLanded() && HullVelocity.IsNearlyZero() && TurnRatesRadS.IsNearlyZero())return 0.;
    const FVector Turn=SurveyFlight::Turn(ShipModel,Delivery.LoadedKg(),TurnRatesRadS,{},0,false,Dt);
    RollRate=-FMath::RadiansToDegrees(TurnRatesRadS.X);
    const FQuat Frame=(Ship->GetActorQuat()*FQuat::MakeFromRotationVector(Turn)).GetNormalized();
    return FlyVessel(ShipPosition(),Frame,{},Dt);
}

void ASurveyPawn::MovePerson(const FVector& Input,bool Jump,double Dt,const FTransform& PreviousHull)
{
    if(Dt<=0.)return;
    const FTransform Hull=Ship->GetActorTransform();
    FVector P=GetActorLocation(),Up=GetActorUpVector();
    FVector PreviousEye=PreviousHull.InverseTransformPosition(P);
    auto FootGap=[&](FVector Eye,const FSurveyGravity& Field,double Lift,const FTransform& Pose,bool& OnShip) {
        double Gap=DBL_MAX;
        FHitResult Hit;
        if(Field.Zone==ESurveyGravity::Planet) {
            const FVector Center=PlanetCenterAt(Eye);
            Gap=(Center.IsZero()?Eye.Size()-WalkingFloor(GetWorld(),Eye+Field.Up*Lift):GroundClearanceAt(Eye))-EyeHeight;
        } else {
            const FVector Feet=Eye-Field.Up*EyeHeight;
            if(GetWorld()->LineTraceSingleByChannel(Hit,Feet+Field.Up*(32.+Lift),Feet-Field.Up*180.,ECC_GameTraceChannel1) &&
                Hit.ImpactNormal.Dot(Field.Up)>.55)Gap=(Feet-Hit.ImpactPoint).Dot(Field.Up);
        }
        const FVector Local=Pose.InverseTransformPosition(Eye);
        if(Local.SizeSquared()<FMath::Square(1200.) && Pose.GetUnitAxis(EAxis::Z).Dot(Field.Up)>.55) {
            // Query the moving tread in the hull pose published to the collision scene.
            const FVector SoleUp=Hull.TransformVectorNoScale(Pose.InverseTransformVectorNoScale(Field.Up));
            const FVector Feet=Hull.TransformPosition(Local)-SoleUp*EyeHeight;
            if(GetWorld()->SweepSingleByChannel(Hit,Feet+SoleUp*(60.+Lift),Feet-SoleUp*170.,FQuat::Identity,
                ECC_GameTraceChannel3,FCollisionShape::MakeSphere(12.f)) && Hit.GetActor()==Ship) {
                const double TreadGap=(Feet-Hit.ImpactPoint).Dot(SoleUp);
                if(TreadGap<Gap) { OnShip=true;Gap=TreadGap; }
            }
        }
        return Gap;
    };
    // Sample along the trajectory so a slow frame can cross a field boundary and still land.
    const int Steps=FMath::Max(1,FMath::CeilToInt(Dt*30.));
    const double Time=Dt/Steps;
    FTransform From=PreviousHull;
    FVector Right=GetActorRightVector();
    for(int Step=0;Step<Steps;++Step) {
        FTransform To;
        To.Blend(PreviousHull,Hull,double(Step+1)/Steps);
        const auto Field=GravityAt(P,From);
        if(Field.Zone==ESurveyGravity::Cabin) { BoardCabin(PreviousEye,PreviousHull,Dt);return; }
        if(Field.Region!=INDEX_NONE) {
            SetActorLocation(P);
            BoardStationFrame(Field.Region);
            return;
        }
        const bool Space=Field.Zone==ESurveyGravity::Space;
        const FVector GravityUp=Space?Up:Field.Up;
        // The suit keeps its attitude until its shoulders clear the opening. Gravity already acts in world space.
        if(!Space && !(AccessPose>=FullTravel-.01f && Cabin().InHatchBore(PreviousEye)))Up=GravityUp;
        const FQuat Body=FRotationMatrix::MakeFromZX(Up,SurfaceHeading(Heading,Right,Up)).ToQuat();
        Heading=Body.GetForwardVector();
        Right=Body.GetRightVector();
        const FVector Walk=FVector::VectorPlaneProject(Body.RotateVector(FVector(Input.X,Input.Y,0.).GetClampedToMaxSize(1.)),GravityUp);
        const bool AtHatch=Cabin().NearExteriorDoor(PreviousEye);
        const double WalkSpeed=AtHatch?190.:560.;
        const FVector Carrier=(To.TransformPosition(PreviousEye)-P)/Time;
        bool OnShip=false;
        const double Gap=Space?DBL_MAX:FootGap(P,Field,0.,From,OnShip);
        const FVector SupportSpeed=OnShip?Carrier:FVector::ZeroVector;
        const bool Grounded=Gap<=1. && (PersonVelocity-SupportSpeed).Dot(GravityUp)<=2.;
        if(Grounded) {
            PersonVelocity=SupportSpeed+Walk*WalkSpeed;
            if(Jump)PersonVelocity+=GravityUp*450.;
        }
        const FVector Gravity=Grounded && !Jump?FVector::ZeroVector:-GravityUp*Field.Acceleration;
        FVector Travel=PersonVelocity*Time+Gravity*(.5*Time*Time);
        if(!Grounded) {
            const FVector Drive=Space?(Body*FRotator(Pitch,0,0).Quaternion()).RotateVector(Input.GetClampedToMaxSize(1.)):Walk;
            if(!Drive.IsNearlyZero()) {
                const double Along=PersonVelocity.Dot(Drive);
                const double Thrust=Space?900.:350.;
                const double Burn=FMath::Clamp(((Space?360.:WalkSpeed)-Along)/Thrust,0.,Time);
                Travel+=Drive*(Thrust*Burn*(Time-.5*Burn));
                PersonVelocity+=Drive*(Thrust*Burn);
            }
        }
        PersonVelocity+=Gravity*Time;
        FVector End=SurveyWalk::Sweep(*GetWorld(),P,P+Travel,Up);
        if(ParkedShip && FVector::DistSquared(P,ParkedShip->GetActorLocation())<FMath::Square(1800.))
            End=SurveyWalk::Sweep(*GetWorld(),P,End,Up,ECC_GameTraceChannel2,Ship);
        const FVector Blocked=Travel-(End-P);
        if(!Blocked.IsNearlyZero(.05)) {
            const FVector Normal=Blocked.GetSafeNormal();
            PersonVelocity-=Normal*FMath::Max(0.,PersonVelocity.Dot(Normal));
        }
        const FVector NextEye=To.InverseTransformPosition(End);
        if(FMath::ClosestPointOnSegment(FVector::ZeroVector,PreviousEye,NextEye).SizeSquared()<FMath::Square(1400.)) {
            // Sweep relative to the moving wall, then remove only velocity into it in that frame.
            const FVector Target=Hull.TransformPosition(NextEye);
            const FVector Swept=SurveyWalk::Sweep(*GetWorld(),Hull.TransformPosition(PreviousEye),Target,
                Hull.TransformVectorNoScale(To.InverseTransformVectorNoScale(Up)),ECC_GameTraceChannel2);
            if(!Swept.Equals(Target,.001)) {
                End=To.TransformPosition(Hull.InverseTransformPosition(Swept));
                const FVector N=To.TransformVectorNoScale(Hull.InverseTransformVectorNoScale(Target-Swept)).GetSafeNormal();
                PersonVelocity-=N*FMath::Max(0.,(PersonVelocity-Carrier).Dot(N));
            }
        }
        if(!Space) {
            bool OnTread=false;
            const double EndGap=FootGap(End,Field,FMath::Max(0.,(P-End).Dot(GravityUp)),To,OnTread);
            const double NormalSpeed=(PersonVelocity-(OnTread?Carrier:FVector::ZeroVector)).Dot(GravityUp);
            const double StepDown=OnShip || OnTread?35.:32.;
            if(NormalSpeed<=.01 && (EndGap<=0. || (Grounded && EndGap<=StepDown))) {
                End-=GravityUp*EndGap;
                PersonVelocity-=GravityUp*NormalSpeed;
            }
        }
        const FVector Eye=To.InverseTransformPosition(End);
        const double Side=Cabin().Side, Sill=Cabin().Sill;
        if(AccessPose>=FullTravel-.01f && Side*PreviousEye.Y>=Sill && Side*Eye.Y<Sill) {
            const double T=(Side*Sill-PreviousEye.Y)/(Eye.Y-PreviousEye.Y);
            const FVector Crossing=FMath::Lerp(PreviousEye,Eye,T);
            if(Cabin().AtPortal(Crossing.X) && FMath::Abs(Crossing.Z-Cabin().Aisle.Z)<45.) {
                BoardCabin({Crossing.X,Side*FMath::Clamp(Side*Eye.Y,0.,Sill),
                    FMath::Clamp(Eye.Z,Cabin().Aisle.Z,Cabin().MaxZ)},PreviousHull,Dt);
                return;
            }
        }
        P=End;PreviousEye=Eye;From=To;Jump=false;
    }
    VerticalSpeed=PersonVelocity.Dot(Up)*.01;
    const FQuat Body=FRotationMatrix::MakeFromZX(Up,Heading).ToQuat();
    Heading=Body.GetForwardVector();
    SetActorLocationAndRotation(P,Body);
    Camera->SetRelativeRotation(FRotator(Pitch,0,0));
}

bool ASurveyPawn::TickStationWalk(APlayerController& PC,float Dt)
{
    using namespace MeridianHabitat;
    auto LeaveWheel=[&] {
        PersonVelocity=OrbitalStation->PassengerFrame(WheelRegion,WestCoach!=INDEX_NONE).ToSystem(
            {WestCoach==INDEX_NONE?WheelEye:CoachEye,PersonVelocity}).VelocityCmPerSecond;
        WheelRegion=INDEX_NONE;JumpSpeed=0.;
        SetShaftView(false);
    };
    if(WheelRegion!=INDEX_NONE) {
        if(GetActorLocation().Equals(PublishedStationEye,.05))PublishStationEye();
        else { WheelRegion=WestCoach=INDEX_NONE;SetShaftView(false); }
    }
    const auto Field=OrbitalStation->GravityAt(GetActorLocation());
    if(WheelRegion>0 && WheelRegion!=MeridianCity::PassengerRegion &&
       Field.Region==INDEX_NONE) { LeaveWheel(); return false; }
    const bool InCar=WheelRegion==0 || WheelRegion==MeridianCity::PassengerRegion;
    if(!InCar && Field.Region!=INDEX_NONE && Field.Region!=WheelRegion) {
        BoardStationFrame(Field.Region);
        return true;
    }
    const bool Controls=!NavigationPanel.IsValid();
    if(!Controls && (WheelRegion==0 || WheelRegion==MeridianCity::PassengerRegion)) {
        FSurveyGravity::MoveOnDeck(WheelEye.Z,JumpSpeed,EyeHeight,WheelRegion==0?277.:280.,false,Dt);
        PublishStationEye();return true;
    }
    if(!Controls && WheelRegion>0 && !OrbitalStation->Residence->SavedState().Seat.IsNone())return true;
    if(WheelRegion==MeridianCity::PassengerRegion)return TickCrossline(PC,Dt);
    const int LandingStop=WheelRegion==INDEX_NONE?OrbitalStation->NearestFixedLanding(GetActorLocation()):WheelRegion;
    const FTransform LandingPose=OrbitalStation->LandingFrame(LandingStop);
    if(Controls && WheelRegion>0 && OrbitalStation->City->Ready()) {
        auto& City=*OrbitalStation->City;
        if(PC.WasInputKeyJustPressed(EKeys::F) && WestCoach==INDEX_NONE &&
           MeridianCity::AtPlatform(MeridianCity::RailFrame(WheelRegion-1).InverseTransformPosition(WheelEye)*.01)){
            City.Call(WheelRegion);return true;
        }
    }
    const FVector OnLanding=LandingPose.InverseTransformPosition(GetActorLocation())*.01;
    const bool AtCall=FVector::Dist(OnLanding,FVector(2.39,1.61,1.58))<2.25 && OnLanding.X>=CarFront;
    if(Controls && WheelRegion!=0) {
        if(OrbitalStation->OpenAt(LandingStop) && OnLanding.X>-.4 && OnLanding.X<CarFront-.05 &&
           FMath::Abs(OnLanding.Y)<DoorHalfWidth && FMath::Abs(OnLanding.Z-EyeM)<.50) {
            BoardStationFrame(0); return true;
        }
        if(AtCall && PC.WasInputKeyJustPressed(EKeys::F)) {
            OrbitalStation->RequestLift(LandingStop); return true;
        }
    }
    if(WheelRegion==INDEX_NONE) {
        const int LockZone=OrbitalStation->AirlockZone(GetActorLocation());
        if(Controls && LockZone!=INDEX_NONE && (PC.WasInputKeyJustPressed(EKeys::F) || PC.WasInputKeyJustPressed(EKeys::G))) {
            OrbitalStation->SetAirlockTarget(LockZone==2 || (LockZone==1 && PC.WasInputKeyJustPressed(EKeys::F)));
            return true;
        }
        if(!Controls || Field.Zone!=ESurveyGravity::Dock || OnLanding.SizeSquared()>FMath::Square(130.))return false;
        if(PC.WasInputKeyJustPressed(EKeys::F) && OrbitalStation->City->InspectAtlas(GetActorLocation(),Camera->GetForwardVector()))return true;
        const auto& Fixed=OrbitalStation->GetActorTransform();
        return UseResidence(PC,Dock,Fixed.InverseTransformPosition(GetActorLocation()),
                            Fixed.InverseTransformVectorNoScale(Camera->GetForwardVector()));
    }
    if(Controls && PC.WasInputKeyJustPressed(EKeys::F5)) WriteCheckpoint();
    if(Controls && PC.WasInputKeyJustPressed(EKeys::F9) && ContinueCheckpoint()) return true;
    if(Controls && PC.WasInputKeyJustPressed(EKeys::N)) {OpenNavigation();return true;}
    const bool Car=WheelRegion==0;
    const FTransform Frame=Car?OrbitalStation->CarFrame():OrbitalStation->WheelFrame();
    const FVector LocalUp=WestCoach!=INDEX_NONE?OrbitalStation->City->WestLine.Pose().GetUnitAxis(EAxis::Z):
        Car?FVector::ZAxisVector:-FVector(0,WheelEye.Y,WheelEye.Z).GetSafeNormal();
    float Dx=0.f,Dy=0.f;
    if(Controls)PC.GetInputMouseDelta(Dx,Dy);
    WheelHeading=FVector::VectorPlaneProject(WheelHeading,LocalUp).GetSafeNormal().RotateAngleAxis(Dx*.16,LocalUp);
    Pitch=FMath::Clamp(Pitch+Dy*.16,-85.,85.);
    const FVector Keys=Controls?FMotionKeys(PC).Direction:FVector::ZeroVector;
    const FVector Move=(WheelHeading*Keys.X+(LocalUp^WheelHeading)*Keys.Y).GetClampedToMaxSize(1.);
    if(WestCoach!=INDEX_NONE){WalkLocalCoach(PC,Move,Dt,Controls);return true;}
    if(Car) {
        OrbitalStation->Residence->HandLabel(0,nullptr,WheelEye,{});
        WheelEye+=Move*(230.*FMath::Min(Dt,.08f));
        const bool Doorway=OrbitalStation->OpenAt(OrbitalStation->LiftStop()) && FMath::Abs(WheelEye.Y)<78.;
        WheelEye.X=FMath::Clamp(WheelEye.X,-126.,Doorway?256.:152.);
        WheelEye.Y=FMath::Clamp(WheelEye.Y,WheelEye.X>152.?-78.:-192.,WheelEye.X>152.?78.:192.);
        FSurveyGravity::MoveOnDeck(WheelEye.Z,JumpSpeed,EyeHeight,277.,PC.WasInputKeyJustPressed(EKeys::SpaceBar),Dt);
        PersonVelocity=Move*230.+FVector::ZAxisVector*JumpSpeed;
        SetShaftView(OrbitalStation->LiftPhase()==EStationLiftPhase::Travelling && PC.GetViewTarget()==this);
        PublishStationEye();
        if(Doorway && WheelEye.X>=234.) {
            const int Stop=OrbitalStation->LiftStop();
            if(FixedStop(Stop)) {
                PersonVelocity=OrbitalStation->PassengerFrame(0).ToSystem({WheelEye,PersonVelocity}).VelocityCmPerSecond;
                WheelRegion=INDEX_NONE;JumpSpeed=0.;
            }
            else BoardStationFrame(Stop);
        } else if(PC.WasInputKeyJustPressed(EKeys::F) && OrbitalStation->OpenAt(OrbitalStation->LiftStop()) &&
                  FVector::Dist(WheelEye,FVector(-162,0,152))<219.) OpenStationDirectory();
        return true;
    }
    const double Tilt=FMath::DegreesToRadians(Pitch);
    if(Controls && UseResidence(PC,WheelRegion,WheelEye,WheelHeading*FMath::Cos(Tilt)+LocalUp*FMath::Sin(Tilt)))return true;
    if(Controls && WheelRegion==1 && PC.WasInputKeyJustPressed(EKeys::F)) {
        FVector P;
        const int Stop=FGinkgoLine::Platform(WheelEye,P);
        if(Stop!=INDEX_NONE && P.Z<3.2 && P.X<15.65) {
            auto& Line=OrbitalStation->City->WestLine;
            Line.Request(Stop);
            Report(Line.Open(Stop)?TEXT("Train ready   /   Walk through an open door"):TEXT("Train requested"));
            return true;
        }
    }
    double Grade=0.;
    auto UnderFoot=[&](FVector Eye,FVector Up,double& Gap,double ProbeLift=0.) {
        const FVector Foot=Eye-Up*EyeHeight;
        FHitResult Hit;
        const bool Found=GetWorld()->LineTraceSingleByChannel(Hit,Foot+Up*(32.+ProbeLift),Foot-Up*32.,ECC_GameTraceChannel1);
        if(Found && Hit.ImpactNormal.Dot(Up)<=.7)return false;
        if(Found) {
            Gap=(Foot-Hit.ImpactPoint).Dot(Up);
            const double Cosine=Hit.ImpactNormal.Dot(Up);
            // The garden stair stringers carry a continuous pitch line (about 1:1.85).
            // Follow that measured slope downhill without increasing drop tolerance on flat ledges.
            static const FName StairTag(TEXT("GardenStair"));
            const double MaxGrade=Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(StairTag)?.60:.30;
            Grade=FMath::Max(Grade,FMath::Min(MaxGrade,FMath::Sqrt(FMath::Max(0.,1./(Cosine*Cosine)-1.))));
            if(Hit.GetComponent()!=OrbitalStation->RotorMesh())return true;
        }
        // The ray still decides which surface supports the player. For the main
        // deck, avoid feeding world-space contact noise back into each substep.
        // Only bridge a missed ray on a shared plate edge inside the continuous floor.
        const FVector Local=Frame.InverseTransformPosition(Foot);
        const double Angle=FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Local.Z),FMath::Abs(Local.Y)));
        if(FMath::Abs(Local.X)<=WindowX*100. && Angle<=HalfArc) {
            const double PlateGap=DeckRadiusCm(Local)-FVector2D(Local.Y,Local.Z).Size();
            if(Found && FMath::Abs(Gap-PlateGap)<.20)Gap=PlateGap;
            if(!Found && FMath::Abs(PlateGap)<3. && FMath::Abs(Angle-FMath::GridSnap(Angle,FloorStep))<.0001) {
                Gap=PlateGap;return true;
            }
        }
        return Found;
    };
    const bool Jump=Controls && PC.WasInputKeyJustPressed(EKeys::SpaceBar);
    const int Steps=FMath::Max(1,FMath::CeilToInt(Dt*30.));
    const double Time=Dt/Steps;
    for(int I=0;I<Steps;++I) {
        const FVector BootUp=-FVector(0,WheelEye.Y,WheelEye.Z).GetSafeNormal();
        const FVector Up=Frame.TransformVectorNoScale(BootUp),Start=Frame.TransformPosition(WheelEye);
        bool Supported=false;Grade=0.;
        double Gap=0.;
        if(JumpSpeed<=.01 && UnderFoot(Start,Up,Gap)) {
            Supported=FMath::Abs(Gap)<3.;
            if(Supported) {
                PersonVelocity=FVector::VectorPlaneProject(Move,BootUp)*560.;JumpSpeed=(I==0 && Jump)?450.:0.;
                // Keep the planted eye in double-precision deck coordinates while the same
                // surface supports it. Avoid reinjecting noise from rotating collision triangles.
                if(bBootPlanted && JumpSpeed==0. && Move.IsNearlyZero())break;
            }
        }
        const bool Free=!Supported || JumpSpeed!=0.;
        FVector AlongDeck=FVector::VectorPlaneProject(PersonVelocity,BootUp);
        FVector End=Start+Frame.TransformVectorNoScale(AlongDeck)*Time;
        if(Free) {
            const auto Motion=OrbitalStation->PassengerFrame(WheelRegion).Drift({WheelEye,AlongDeck+BootUp*JumpSpeed},Time);
            End=Frame.TransformPosition(Motion.PositionCm);
            const FVector NewUp=-FVector(0,Motion.PositionCm.Y,Motion.PositionCm.Z).GetSafeNormal();
            JumpSpeed=Motion.VelocityCmPerSecond.Dot(NewUp);
            AlongDeck=Motion.VelocityCmPerSecond-NewUp*JumpSpeed;
        }
        End=SurveyWalk::Sweep(*GetWorld(),Start,End,Up);
        // An opening leaf can be wider than a capsule before the train is
        // boardable. Do not change frames through a still-moving pair of doors.
        const auto& City=*OrbitalStation->City;
        if(!City.OpenAt(WheelRegion) && MeridianCity::AtPlatform(
            MeridianCity::RailFrame(WheelRegion-1).InverseTransformPosition(WheelEye)*.01)) {
            const double Limit=MeridianCity::RailX*100.-272.;
            const double Travel=Frame.GetUnitAxis(EAxis::X).Dot(End-Start);
            End-=Frame.GetUnitAxis(EAxis::X)*FMath::Max(0.,Travel-FMath::Max(0.,Limit-WheelEye.X));
        }
        if(WheelRegion==1 && WheelEye.X< -7800.) {
            FVector At;
            const int Stop=FGinkgoLine::Platform(WheelEye,At);
            if(Stop!=INDEX_NONE && !City.WestLine.Open(Stop) && At.Z<3. &&
               At.X>14.8 && At.X<15.9 && FGinkgoLine::Door(At.Y,-.22)) {
                const auto Axis=Frame.GetUnitAxis(EAxis::X);
                End-=Axis*FMath::Max(0.,Axis.Dot(End-Start)-FMath::Max(0.,(15.23-At.X)*100.));
            }
        }
        bBootPlanted=false;
        if(JumpSpeed<=0 && UnderFoot(End,Up,Gap,FMath::Max(0.,(Start-End).Dot(Up)))) {
            // A planted foot follows a descending ramp as far as its measured
            // grade predicts for this stride. A flat ledge is still a drop.
            const double Follow=FMath::Max(3.,.55+Grade*FVector::Dist(End,Start));
            if(Gap<2. || (Supported && Gap<Follow)) {End-=Up*Gap;JumpSpeed=0.;bBootPlanted=true;}
        }
        WheelEye=Frame.InverseTransformPosition(End);
        // The lip overlaps the chamfered coach hull. Both traces can be
        // valid, but the walking surface is the top of the boarding plate.
        if(bBootPlanted && WheelRegion==1 && WheelEye.X< -7800.) {
            using namespace GinkgoStreet;
            FVector P;
            const int Stop=FGinkgoLine::Platform(WheelEye,P);
            if(Stop!=INDEX_NONE && P.X>=SillStart && P.X<SillEnd+.40 && FGinkgoLine::Door(P.Y,0.)) {
                const double Target=EyeM+SillHeight*FMath::Min(1.,(P.X-SillStart)/(SillEnd-SillStart));
                if(FMath::Abs(P.Z-Target)<.06)
                    WheelEye+=GinkgoStreet::Frame(Stop).GetUnitAxis(EAxis::Z)*((Target-P.Z)*100.);
            }
        }
        const FVector RadialUp=-FVector(0,WheelEye.Y,WheelEye.Z).GetSafeNormal();
        PersonVelocity=AlongDeck+RadialUp*JumpSpeed;
    }
    PublishStationEye();
    const int EndRegion=OrbitalStation->GravityAt(GetActorLocation()).Region;
    if(EndRegion==INDEX_NONE)LeaveWheel();
    else if(EndRegion==MeridianCity::PassengerRegion && OrbitalStation->City->OpenAt(WheelRegion))
        BoardStationFrame(EndRegion);
    else if(WheelRegion==1)SyncLocalPassenger();
    return true;
}

void ASurveyPawn::EnterCabin(FVector LocalEye)
{
    bDockKeyPending=bDockKeyConsumed=false;DockKeyTime=0.;
    bFlying=false;
    SetShaftView(false);
    WheelRegion=INDEX_NONE;
    PersonVelocity=FVector::ZeroVector;
    bInCabin=true;
    VerticalSpeed=JumpSpeed=Pitch=CabinYaw=0.;
    UpdateViewMount();
    SetActorLocationAndRotation(Ship->GetActorTransform().TransformPosition(LocalEye),Ship->GetActorQuat());
    Heading=Ship->GetActorForwardVector();
}

void ASurveyPawn::BoardCabin(FVector LocalEye,const FTransform& PreviousHull,double Dt)
{
    const FTransform Hull=Ship->GetActorTransform();
    const FRotator Look=Hull.InverseTransformRotation(GetActorQuat()*FRotator(Pitch,0,0).Quaternion()).Rotator();
    auto Carrier=FSurveyBodyFrame::Moving(PreviousHull,Hull,Dt);
    Carrier.OriginVelocityCmPerSecond=HullVelocity;
    FVector Velocity=PersonVelocity;
    if(WheelRegion!=INDEX_NONE && OrbitalStation)
        Velocity=OrbitalStation->PassengerFrame(WheelRegion,WestCoach!=INDEX_NONE).ToSystem(
            {WestCoach==INDEX_NONE?WheelEye:CoachEye,PersonVelocity}).VelocityCmPerSecond;
    EnterCabin(LocalEye);
    PersonVelocity=Carrier.ToLocal({Hull.TransformPosition(LocalEye),Velocity}).VelocityCmPerSecond;
    JumpSpeed=PersonVelocity.Z;
    CabinYaw=Look.Yaw;Pitch=FMath::Clamp(Look.Pitch,-85.,85.);
    SetActorRotation(Hull.GetRotation()*FRotator(0,CabinYaw,0).Quaternion());
    Heading=GetActorForwardVector();
    Camera->SetRelativeRotation(FRotator(Pitch,0,0));
}

void ASurveyPawn::TickCabin(APlayerController& PC,float Dt,float Dx,const FTransform& PreviousHull)
{
    const FTransform Frame=Ship->GetActorTransform();
    FVector Eye=Frame.InverseTransformPosition(GetActorLocation());
    CabinYaw=FMath::UnwindDegrees(CabinYaw+Dx*.16);
    const FRotator Look(0,CabinYaw,0);
    const bool Controls=!NavigationPanel.IsValid();
    const FVector Keys=Controls?FMotionKeys(PC).Direction:FVector::ZeroVector;
    if(Eye.Z<=Cabin().Aisle.Z+.01 && JumpSpeed<=0.)
        PersonVelocity=Look.RotateVector(FVector(Keys.X,Keys.Y,0.).GetClampedToMaxSize(1.))*220.;
    Eye.X+=PersonVelocity.X*Dt;
    Eye.Y+=PersonVelocity.Y*Dt;
    // Walkable deck inset by the pilot's shoulder radius, ending behind the seat back.
    const auto& Layout=Cabin();
    if(Eye.X<Layout.MinX || Eye.X>Layout.MaxX) { Eye.X=FMath::Clamp(Eye.X,Layout.MinX,Layout.MaxX);PersonVelocity.X=0.; }
    const double AisleHalfWidth=Layout.Width(Eye.X);
    const bool AtPortal=Cabin().AtPortal(Eye.X);
    const bool CanExit=AccessPose>=FullTravel-.01f && (ClampedPort==INDEX_NONE || OrbitalStation->BridgeWalkable(ClampedPort));
    // The shoulder clearance narrows at the circular hatch. Slide along the
    // inner trim before the capsule meets the inclined top step outside.
    if(AtPortal && CanExit && Eye.Y< -90.) {
        const double Gap=FMath::Lerp(36.,20.,FMath::SmoothStep(90.,-SurveyVessel::AirlockSillY,-Eye.Y));
        const double X=FMath::Clamp(Eye.X,220.-Gap,220.+Gap);
        if(X!=Eye.X)PersonVelocity.X=(X-Eye.X)/FMath::Max(double(Dt),.0001);
        Eye.X=X;
    }
    const double Limit=AtPortal ? (CanExit ? 155. : 96.) : AisleHalfWidth;
    const double Outward=Layout.Side*Eye.Y;
    if(Outward< -AisleHalfWidth || ((!CanExit || !AtPortal) && Outward>Limit))PersonVelocity.Y=0.;
    Eye.Y=Layout.Side*FMath::Clamp(Outward,-AisleHalfWidth,Limit);
    FSurveyGravity::MoveOnDeck(Eye.Z,JumpSpeed,Cabin().Aisle.Z,Cabin().MaxZ,
        Controls && PC.WasInputKeyJustPressed(EKeys::SpaceBar),Dt);
    PersonVelocity.Z=JumpSpeed;
    SetActorLocationAndRotation(Frame.TransformPosition(Eye),Frame.GetRotation()*Look.Quaternion());
    Heading=GetActorForwardVector();
    Camera->SetRelativeRotation(FRotator(Pitch,0,0));
    if(AtPortal && CanExit && Layout.Side*Eye.Y>Layout.Sill+.01)
    {
        bInCabin=false;
        auto Carrier=FSurveyBodyFrame::Moving(PreviousHull,Frame,Dt);
        Carrier.OriginVelocityCmPerSecond=HullVelocity;
        PersonVelocity=Carrier.ToSystem({Eye,PersonVelocity}).VelocityCmPerSecond;
        JumpSpeed=0.;
        return;
    }
    if(!Controls || !PC.WasInputKeyJustPressed(EKeys::F)) return;
    if(Layout.AtSeat(Eye))
    {
        bFlying=true; bInCabin=false; Heading=ShipLevelHeading(); Pitch=0.;
        SetActorLocationAndRotation(Frame.GetLocation(),Frame.GetRotation());
        UpdateViewMount();
    }
    else if(Layout.AtDoor(Eye))
    {
        bHatchOpen=!bHatchOpen;
    }
    else Report(TEXT("Approach pilot seat or side hatch"));
}

bool ASurveyPawn::UseSurveyDesk()
{
    const auto* Desk = NearbyDesk();
    if (!Desk || !Quarry) return false;
    if (Desk->IsQuarry())
        return MarkPosition(TEXT("Core 04 / columnar basalt"), Desk->ServicePoint(), TEXT("Quarry core record"));
    return MarkPosition(TEXT("Quarry 04 / sample counter"), Quarry->ServicePoint(), TEXT("Exchange dispatch"));
}

void ASurveyPawn::TickRover(APlayerController& PC, float Dt)
{
    if (!IsValid(Rover))
    {
        bDrivingRover = false;
        UpdateViewMount();
        return;
    }
    if (Dt > 0.f && PC.WasInputKeyJustPressed(EKeys::F))
    {
        const bool bMoving = FMath::Abs(Rover->SpeedCmPerSecond()) > 35.;
        FVector Exit;
        if (Rover->FindExit(*this, RoverExitSide, Exit))
        {
            bDrivingRover = false;
            Heading = FVector::VectorPlaneProject(Rover->GetActorForwardVector(), Exit.GetSafeNormal()).GetSafeNormal();
            Pitch = JumpSpeed = VerticalSpeed = 0.;
            SetActorLocationAndRotation(Exit, FRotationMatrix::MakeFromZX(Exit.GetSafeNormal(), Heading).ToQuat());
            UpdateViewMount();
            return;
        }
        Report(bMoving ? TEXT("Stop the TR-06 before leaving the seat") : TEXT("TR-06 exits are obstructed"));
    }
    auto Axis = [&PC](FKey Positive, FKey Negative)
    {
        return int(PC.IsInputKeyDown(Positive)) - int(PC.IsInputKeyDown(Negative));
    };
    if (Dt > 0.f)
        Rover->Drive(Axis(EKeys::W, EKeys::S), Axis(EKeys::D, EKeys::A), PC.IsInputKeyDown(EKeys::SpaceBar), Dt, *this);
    float Dx, Dy;
    PC.GetInputMouseDelta(Dx, Dy);
    RoverYaw = FMath::Clamp(RoverYaw + Dx * .16, -115., 115.);
    RoverPitch = FMath::Clamp(RoverPitch + Dy * .16, -65., 65.);
    SetActorLocationAndRotation(Rover->DriverEye(), Rover->GetActorQuat());
    Camera->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(RoverPitch, RoverYaw, 0.));
    if (!PC.IsInputKeyDown(EKeys::V)) return;

    const FVector Aim = GetActorLocation();
    const FVector Desired = Rover->GetActorTransform().TransformPosition(FVector(-610., 0., 330.));
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TR06Camera), false, this);
    Params.AddIgnoredActor(Rover);
    FVector View = Desired;
    for (const auto Channel : {ECC_GameTraceChannel1, ECC_GameTraceChannel2})
    {
        FHitResult Hit;
        if (GetWorld()->SweepSingleByChannel(Hit, Aim, View, FQuat::Identity,
                Channel, FCollisionShape::MakeSphere(15.f), Params))
            View = Hit.Location;
    }
    if (FVector::DistSquared(View, Aim) < FMath::Square(60.)) return;
    Camera->SetWorldLocationAndRotation(View,
        FRotationMatrix::MakeFromXZ(Aim - View, Rover->GetActorUpVector()).ToQuat());
}

FString ASurveyPawn::TransitHint(const FSurveyRouteLeg& Leg) const
{
    if (!bFlying && !bInCabin && !bRiding && TravelTarget == INDEX_NONE && IsValid(Rover))
    {
        const FVector Eye = GetActorLocation();
        if (Rover->CanBoard(Eye, *this)) return TEXT("TR-06  |  F  Board");
        const double Distance = FVector::Dist(Eye, Rover->GetActorLocation()) * .01;
        if (Distance < 25.) return FString::Printf(TEXT("TR-06  |  %.0f m  |  Board from either side"), Distance);
    }
    if(!Port || bFlying || GravityAt(GetActorLocation()).Zone==ESurveyGravity::Space) return {};
    if(LiftBank!=INDEX_NONE)return TransferHint(INDEX_NONE);
    if(bRiding){
        if(!Port->IsMoving())return TEXT("MERIDIAN EXPRESS   |   Walk out through the open door   /   F  Depart");
        return FString(Port->CityBound()?TEXT("MERIDIAN EXPRESS  >  Civic Commons"):TEXT("MERIDIAN EXPRESS  >  Spaceport"))+TEXT("   |   WASD  Walk");
    }
    const FVector P=GetActorLocation();
    if(TravelTarget!=INDEX_NONE){
        const FString Board=Port->MetroBoard(TravelTarget,true);
        if(Board.IsEmpty())return TEXT("Lift to ")+Port->Stops()[TravelTarget].Label;
        return Port->MetroMoving(TravelTarget)?Board+TEXT("   |   WASD  Walk"):
            TEXT("DISTRICT TRANSIT   |   Walk out through the open door   /   F  Depart");
    }
    if(Freight){
        const FString Airlock=Freight->AirlockHint(P);
        if(!Airlock.IsEmpty())return Airlock;
        const int Site=Freight->TerminalAt(P);
        if(Site!=INDEX_NONE)return Freight->Sites()[Site].Code + TEXT("   |   F  ") +
            (Freight->Sites()[Site].Hub()?TEXT("Regional dispatch"):TEXT("Assay and return manifest"));
    }
    const int Interior=Port->NearbyInteriorStop(P);
    if(Interior!=INDEX_NONE && Port->Stops()[Interior].Network.ToString().StartsWith(TEXT("Metro")))
        return Port->MetroBoard(Interior)+(Port->MetroAt(Interior)?TEXT("   /   Walk in, then F to depart"):TEXT(""));
    if(Interior!=INDEX_NONE){
        const FString Lift=TransferHint(Interior);
        if(!Lift.IsEmpty())return Lift;
        if(!Leg.Hint.IsEmpty() && Leg.Target.Equals(Port->StopEye(Interior),1.))return Leg.Hint;
        return FString::Printf(TEXT("%s   |   F  Destinations"),*Port->Stops()[Interior].Label);
    }
    if (const auto* Desk = NearbyDesk())
    {
        const auto Exterior = ExteriorSample(P);
        const double Inside = Desk->LockerPressure();
        return FString::Printf(TEXT("%s   |   G  %s   |   Locker %.1f kPa   Outside %.1f   Delta %+.1f kPa"),
            Desk->IsQuarry() ? TEXT("F  Log basalt core") : TEXT("F  Chart quarry route"),
            Desk->IsVenting() ? TEXT("Pressurize") : TEXT("Vent"),
            Inside*.001, Exterior.PressurePa*.001, SurveyAtmosphere::PressureDifferencePa(Inside, Exterior)*.001);
    }
    const int Stop=Port->NearbyStation(P);
    if(Stop!=INDEX_NONE)
    {
        if(Port->IsMoving()) return TEXT("MERIDIAN EXPRESS  |  Train in service");
        return Stop==int(Port->CityBound()) ? TEXT("MERIDIAN EXPRESS  |  T to board   /   Walk in, then F to depart") : TEXT("MERIDIAN EXPRESS  |  T to call train");
    }
    if (!Leg.Hint.IsEmpty()) return Leg.Hint;
    if (Exchange && FVector::DistSquared(P, Exchange->ServicePoint()) < FMath::Square(8500.))
        return FString::Printf(TEXT("Geological exchange  |  %.0f m to survey desk"),
            FVector::Dist(P, Exchange->ServicePoint()) * .01);
    if (Quarry && FVector::DistSquared(P, Quarry->ServicePoint()) < FMath::Square(8500.))
        return FString::Printf(TEXT("Quarry 04  |  %.0f m to sample counter"),
            FVector::Dist(P, Quarry->ServicePoint()) * .01);
    double Metres=0.;
    const int Closest=Port->ClosestTerminal(P,Metres);
    if(Closest!=INDEX_NONE){
        if(Metres<24. && Port->Stops()[Closest].Network.ToString().StartsWith(TEXT("Metro")))
            return FString::Printf(TEXT("Boarding line  %.0f m   |   %s"),Metres,*Port->MetroBoard(Closest));
        const FVector D=Port->StopEye(Closest)-P;
        const double Turn=FMath::RadiansToDegrees(FMath::Atan2(D.Dot(GetActorRightVector()),D.Dot(GetActorForwardVector())));
        return FString::Printf(TEXT("%s   |   %.0f m   |   %s %.0f deg"),*Port->Stops()[Closest].Label,Metres,
            Turn<0?TEXT("Left"):TEXT("Right"),FMath::Abs(Turn));
    }
    const double Distance=FVector::Dist(P,Port->StationExit(false))/100.;
    if(Distance<120.) return FString::Printf(TEXT("City express platform  |  %.0f m east of apron entrance ahead"),Distance);
    return {};
}
void ASurveyHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* Pilot = Cast<ASurveyPawn>(GetOwningPawn());
    if (!Pilot) return;
    if (FieldMap && (Pilot->IsDrivingRover() || Pilot->IsFlying())) FieldMap->ResetArrival();
    // UE can paint the HUD before the first pawn tick installs the title widget.
    // Start the area's five-second caption on the first playable frame.
    if(!Canvas || Pilot->bFirstTick || Pilot->Title || Pilot->NavigationPanel.IsValid()) return;
    if (Pilot->StationRegion() != INDEX_NONE)
    {
        DrawFieldMap(*Pilot);
        if (Pilot->WestCoach != INDEX_NONE || Pilot->StationRegion() == MeridianCity::PassengerRegion)
            DrawRailPrompts(*Pilot);
        else DrawFieldPrompts(*Pilot, Pilot->StationHint(), {});
        return;
    }
    if (Pilot->IsDrivingRover() && IsValid(Pilot->Rover))
    {
        DrawRoverInstruments(*Pilot);
        return;
    }
    const FString Objective = Pilot->Contracts().Objective();
    if(Pilot->IsFlying())
    {
        if (!Objective.IsEmpty()) DrawText(Objective, FLinearColor(.98, .68, .37), 28, Canvas->ClipY - 44.f);
        DrawCockpit(*Pilot);
        DrawBerthing(*Pilot);
        const FVector P=Pilot->GetActorLocation();
        if(GetOwningPlayerController()->IsInputKeyDown(EKeys::V) &&
            Pilot->ExteriorSample(P).PressurePa>0.) DrawAtmosphereInstruments(*Pilot);
        return;
    }
    DrawAtmosphereInstruments(*Pilot);
    const float W=Canvas->ClipX,H=Canvas->ClipY;
    const FLinearColor Waypoint(1.f,.66f,.25f);
    const FVector P=Pilot->GetActorLocation(), Up=(P-Pilot->PlanetCenterAt(P)).GetSafeNormal();
    const FSurveyRouteLeg Leg=Pilot->RouteLeg();
    const bool Guided=!Leg.Label.IsEmpty();
    FVector Target=Guided?Leg.Target:Pilot->TargetPosition();
    const TCHAR* DockLabel=nullptr;
    const TCHAR* DockHint=nullptr;
    if(!Pilot->InCabin() && IsValid(Pilot->OrbitalStation) && Pilot->OrbitalStation->GravityAt(P).Zone==ESurveyGravity::Dock) {
        const FTransform& Frame=Pilot->OrbitalStation->GetActorTransform();
        const FVector Local=Frame.InverseTransformPosition(P)*.01;
        using namespace MeridianStation;
        const double Across=FMath::Abs(Local.X-PadCenterX);
        const bool LookingOut=Pilot->GetActorForwardVector().Dot(Frame.GetUnitAxis(EAxis::Y))>.55;
        if(FMath::Abs(Local.Z-MeridianBerth::HubFloor-EyeHeight*.01)<2.) {
            const int Portal=Local.X<295.?0:1;
            const double X=MeridianBerth::PortX(Portal);
            const bool ToShip=LookingOut && FMath::Abs(Local.X-X)<5.;
            DockLabel=ToShip?MeridianBerth::PortName(Portal):TEXT("Axial hub / Lift 01");
            DockHint=ToShip?(Pilot->OrbitalStation->BridgeWalkable(Portal)?TEXT("Passage to ship open"):TEXT("Transfer collar sealed")):
                TEXT("Follow the amber line to the residential lift");
            FVector Aim=ToShip?FVector(X,MeridianBerth::CollarY,Local.Z):FVector(275.39,121.61,Local.Z);
            if(!ToShip && Local.Y>125.5)Aim=FVector(X,121.,Local.Z);
            Target=Frame.TransformPosition(Aim*100.);
        } else if(FMath::Abs(Local.Z-DeckZ-EyeHeight*.01)<2.) {
            double TargetY=GalleryEntryY;
            if(Across<DeckHalfWidth && Local.Y>=GalleryEntryY && Local.Y<411.) {
                DockLabel=TEXT("Dock 01 / Transfer gallery");
                DockHint=TEXT("Follow the blue deck line");
            } else if(Across<GalleryHalfWidth && Local.Y>=ReceivingDoorY && Local.Y<GalleryEntryY) {
                DockLabel=LookingOut?TEXT("Transfer gallery / Dock 01"):TEXT("Transfer gallery / Receiving 01");
                DockHint=LookingOut?TEXT("Vent the airlock before leaving"):TEXT("Pressurize the airlock before entering");
                TargetY=LookingOut?GalleryEntryY+1.5:ReceivingDoorY-1.5;
            } else if(Across<ReceivingHalfWidth && Local.Y>ReceivingRearY && Local.Y<ReceivingDoorY) {
                DockLabel=LookingOut?TEXT("Receiving 01 / Dock exit"):TEXT("Receiving 01 / Manifest desk");
                DockHint=LookingOut?TEXT("Return to Dock 01 through the gallery"):TEXT("Dock plan and manifest at the duty desk");
                TargetY=LookingOut?ReceivingDoorY+1.5:40.6;
            }
            if(DockLabel) Target=Frame.TransformPosition(FVector(PadCenterX,TargetY,DeckZ+EyeHeight*.01)*100.);
            if(Pilot->OrbitalStation->AirlockZone(P)!=INDEX_NONE) {
                DockLabel=TEXT("Dock 01 / Airlock");
                DockHint=TEXT("Apron  0 kPa    /    Station  101.3 kPa");
            } else if(DockLabel && Local.Y<MeridianBerth::InsideGate-3. && Local.Y>ReceivingDoorY && !LookingOut)
                DockHint=TEXT("Follow the aisle to Receiving 01");
        }
    }
    const FVector TargetUp=(Target-Pilot->PlanetCenterAt(P)).GetSafeNormal();
    const double Angle=FMath::Atan2(FVector::CrossProduct(Up,TargetUp).Size(),FVector::DotProduct(Up,TargetUp));
    // At crew-room distances the two planetary unit normals can differ by
    // less than the normalization tolerance. Use the displacement in cm.
    FVector Course=FVector::VectorPlaneProject(Target-P,Up).GetSafeNormal();
    FVector East=FVector::CrossProduct(FVector::ZAxisVector,Up).GetSafeNormal();
    if(East.IsNearlyZero()) East=FVector::YAxisVector;
    const FVector North=FVector::CrossProduct(Up,East);
    if(Course.IsNearlyZero()) Course=North;
    const double Bearing=FMath::Fmod(360.+FMath::RadiansToDegrees(FMath::Atan2(Course.Dot(East),Course.Dot(North))),360.);
    const double Relative=FMath::RadiansToDegrees(FMath::Atan2(Course.Dot(Pilot->GetActorRightVector()),Course.Dot(Pilot->GetActorForwardVector())));
    const double Distance=FVector::Dist(P,Target)*.01;
    const bool ShowTarget = Guided || DockLabel || Distance > 8.;
    DrawFieldMap(*Pilot, ShowTarget ? &Target : nullptr);
    const bool Details = GetOwningPlayerController()->IsInputKeyDown(EKeys::V);
    if (ShowTarget || Details || Pilot->GravityAt(P).Zone == ESurveyGravity::Space)
    {
        const FString Label = DockLabel ? FString(DockLabel) : Guided ? Leg.Label : Pilot->TargetLabel(Pilot->VisibleDestination());
        const FString Turn = FMath::Abs(Relative) < 2. ? FString(TEXT("Ahead")) :
            FString::Printf(TEXT("%s %.0f°"), Relative < 0 ? TEXT("Left") : TEXT("Right"), FMath::Abs(Relative));
        const FString CourseText = FString::Printf(TEXT("%s     %03d°     %s"),
            *(Distance > 1000. ? FString::Printf(TEXT("%.2f km"),Distance/1000.) : FString::Printf(TEXT("%.0f m"),Distance)),
            FMath::RoundToInt(Bearing) % 360, *Turn);
        FString Status;
        if (DockHint) Status = DockHint;
        else if (Details || Pilot->GravityAt(P).Zone == ESurveyGravity::Space)
            Status = FString::Printf(TEXT("%s    AGL %.1f m    Vertical %+.1f m/s"), Pilot->bInCabin ? TEXT("CABIN") :
                Pilot->GravityAt(P).Zone == ESurveyGravity::Space ? TEXT("EVA / 0 g") : TEXT("SURFACE"),
                Pilot->SurfaceClearance()/100., Pilot->VerticalSpeed);
        DrawFieldGuidance(ShowTarget ? Label : FString(), ShowTarget ? CourseText : FString(), Status);
    }
    if(ShowTarget && Angle<.1 && Distance>4. && (Target-P).Dot(Pilot->Camera->GetForwardVector())>0.){
        const FVector Screen=Project(Target+TargetUp*100.);
        if(Screen.X>16 && Screen.X<W-16 && Screen.Y>16 && Screen.Y<H-16){
            const float X=Screen.X,Y=Screen.Y;
            constexpr float R = 6.5f;
            DrawLine(X-R,Y,X,Y-R,Waypoint,1.6f);DrawLine(X,Y-R,X+R,Y,Waypoint,1.6f);
            DrawLine(X+R,Y,X,Y+R,Waypoint,1.6f);DrawLine(X,Y+R,X-R,Y,Waypoint,1.6f);
        }
    }
    FString Hint=Pilot->StationHint();
    if(Hint.IsEmpty() && !Pilot->InCabin()) Hint=Pilot->TransitHint(Leg);
    Hint.ReplaceInline(TEXT(" deg"), TEXT("°"));
    const FVector Local=Pilot->Ship->GetActorTransform().InverseTransformPosition(Pilot->GetActorLocation());
    FString Action;
    const int LockZone=Pilot->OrbitalStation && !Pilot->bInCabin?Pilot->OrbitalStation->AirlockZone(P):INDEX_NONE;
    if(LockZone!=INDEX_NONE) {
        Action=LockZone==1?TEXT("F  Pressurize to station     G  Vent to apron"):TEXT("F  Call airlock to this side");
    } else if(Pilot->bInCabin && Pilot->Cabin().AtSeat(Local)) Action=TEXT("F  Take pilot seat");
    else if((Pilot->bInCabin && Pilot->Cabin().AtDoor(Local)) ||
        (!Pilot->bInCabin && Pilot->Cabin().NearExteriorDoor(Local)))
    {
        if(!Pilot->bHatchOpen) Action=Pilot->IsSurveyLaunch()?TEXT("F  Open starboard hatch"):TEXT("F  Open port hatch");
        else if(!Pilot->IsSurveyLaunch() && Pilot->AccessPose<Pilot->ShellTravel) Action=TEXT("Outer armour sliding aft");
        else if(Pilot->AccessPose<Pilot->FullTravel-.01f) Action=Pilot->ClampedPort==INDEX_NONE?TEXT("Hatch and stair deploying"):TEXT("Opening transfer hatch");
        else if(Pilot->ClampedPort!=INDEX_NONE && !Pilot->OrbitalStation->BridgeWalkable(Pilot->ClampedPort))Action=TEXT("Wait for the station shutter");
        else Action=Pilot->IsSurveyLaunch()?TEXT("Walk through starboard hatch  /  F close"):TEXT("Walk through port hatch  /  F close");
    }
    else if(Pilot->DeliveryTerminalAtPilot()!=INDEX_NONE) Action=TEXT("F  Freight terminal   |   F5 Save   F9 Continue");
    else if(Pilot->GravityAt(P).Zone==ESurveyGravity::Space) Action=TEXT("WASD  Thrust   SPACE / CTRL  Up / down   Release to drift   F5 Save   F9 Continue");
    else if (Pilot->bInCabin) Action = TEXT("WASD  Walk to pilot seat or side hatch");
    else if (Details) Action = TEXT("N Navigation   R Scan   M Mark   F5 Save   F9 Continue   V Atmosphere   F10 Developer");
    DrawFieldPrompts(*Pilot, Hint, Action, Objective,
        LockZone == INDEX_NONE ? -1.f : float(Pilot->OrbitalStation->LockPressure() / MeridianBerth::CabinPa));
}

void ASurveyHUD::DrawCockpit(const ASurveyPawn& Pilot)
{
    const float W=Canvas->ClipX,H=Canvas->ClipY,X=W*.5f,Y=H*.5f;
    if(Pilot.IsExternalView() || Pilot.IsFreeLook())
    {
        const float Scale=FMath::Clamp(H/900.f,.8f,1.4f);
        const float L=28.f*Scale,Top=H-120.f*Scale;
        const FLinearColor Cyan(.27f,.91f,.92f),Light(.88f,.96f,1.f);
        DrawRect(FLinearColor(.004f,.015f,.026f,.72f),L,Top,344.f*Scale,56.f*Scale);
        DrawRect(Cyan,L,Top,2.5f*Scale,56.f*Scale);
        const FString Mode=FString::Printf(TEXT("F4  %s     Z  %s"),
            Pilot.IsExternalView()?TEXT("CHASE"):TEXT("COCKPIT"),Pilot.IsFreeLook()?TEXT("FREE LOOK  /  ARROW KEYS"):TEXT("MOUSE STEER"));
        DrawText(Mode,Cyan,L+12.f*Scale,Top+8.f*Scale,nullptr,Scale);
        const FString Status=FString::Printf(TEXT("%s     %.0f m/s     %s"),Pilot.IsSurveyLaunch()?TEXT("SURVEY LAUNCH"):TEXT("MERIDIAN"),
            Pilot.FlightSpeedMS,Pilot.IsShipLanded()?TEXT("LANDED"):*FString::Printf(TEXT("%.0f m AGL"),Pilot.GroundClearanceAt(Pilot.ShipPosition())*.01));
        DrawText(Status,Light,L+12.f*Scale,Top+30.f*Scale,nullptr,Scale);
    }
    if(Pilot.DrivePhase!=EQuantumPhase::Travelling || Pilot.IsExternalView() || Pilot.IsFreeLook()) return;
    // Speed-dependent streaks sweep out from the flight direction on the windscreen.
    const float Strength=FMath::Clamp(Pilot.FlightSpeedMS/30000.,0.,1.);
    for(int I=0;I<32;++I)
    {
        const double AngleRad=I*2.399963;
        const float Phase=FMath::Frac(I*.618034+Pilot.DriveTime*.65);
        const float Radius=.12f+.87f*Phase;
        const FVector2D Axis(FMath::Cos(AngleRad)*W*.50,FMath::Sin(AngleRad)*H*.28);
        const FVector2D End=FVector2D(X,Y)+Axis*Radius;
        const FVector2D Start=End-Axis*(.045f*Strength*Radius);
        DrawLine(Start.X,Start.Y,End.X,End.Y,FLinearColor(.48f,.78f,1.f,Strength*FMath::Sin(PI*Phase)*.7f),1.f);
    }
}
