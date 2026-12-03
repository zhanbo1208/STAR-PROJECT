#include "SurveyMode.h"
#include "SurveyAtmosphereModel.h"
#include "SurveyOrbitalStation.h"
#include "SurveyPort.h"
#include "SurveyFreight.h"
#include "SurveySettlement.h"
#include "SurveyVessel.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "SurveyTerrain.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
constexpr double ReleaseRadius=15.e5; // centimetres


FVector RouteDirection(FVector From,FVector To)
{
    const FVector Track=To-From;
    if(Track.IsNearlyZero()) return FVector::ZeroVector;
    const FVector Up=From.GetSafeNormal(), TargetUp=To.GetSafeNormal();
    const FVector Closest=From+Track*FMath::Clamp(-From.Dot(Track)/Track.SizeSquared(),0.,1.);
    const double Angle=FMath::Acos(FMath::Clamp(Up.Dot(TargetUp),-1.,1.));
    const double Shell=SurveyTerrain::MeanRadius+20.e5;
    // Long chord routes can cut through the planet. Climb first, then follow
    // short great-circle segments until a direct approach clears the surface.
    if(Closest.Size()<Shell && Angle*SurveyTerrain::MeanRadius>10.e5)
    {
        if(From.Size()<Shell-1.e5) return Up;
        FVector Tangent=FVector::VectorPlaneProject(TargetUp,Up).GetSafeNormal();
        if(Tangent.IsNearlyZero()){FVector Spare;Up.FindBestAxisVectors(Tangent,Spare);}
        const double Lead=FMath::Min(Angle,.025);
        const FVector Waypoint=(Up*FMath::Cos(Lead)+Tangent*FMath::Sin(Lead))*FMath::Max(From.Size(),Shell);
        return (Waypoint-From).GetSafeNormal();
    }
    return Track.GetSafeNormal();
}
}

double ASurveyPawn::CruiseLimitMS(double AltitudeM)
{
    const auto& Planet=SurveyAtmosphere::GetPlanet(0);
    static const double SeaPressure=SurveyAtmosphere::Sample(Planet,0.).PressurePa;
    const double Pressure=SurveyAtmosphere::Sample(Planet,FMath::Max(0.,AltitudeM)).PressurePa;
    return FMath::Lerp(1000.,290.,FMath::Clamp(Pressure/SeaPressure,0.,1.));
}

void ASurveyPawn::BuildQuantumBeacons()
{
    QuantumBeacons.Reset();
    // Local IDs below -1 cannot alias hangars or the player's editable journal.
    // Only stable source codes and actual waypoint fixes are written to saves.
    auto Add=[this](FString Label,FString Source,FVector Fix,int Id=INDEX_NONE)
    {
        QuantumBeacons.Add({Id==INDEX_NONE?-2-QuantumBeacons.Num():Id,MoveTemp(Label),MoveTemp(Source),Fix});
    };
    if(Port)
    {
        Add(TEXT("Q1 / Civic Commons"),TEXT("Quantum/City"),Port->StationExit(true),CityBeacon);
        Add(TEXT("Meridian Spaceport"),TEXT("Quantum/Spaceport"),Port->PadPosition(0));
    }
    if(OrbitalStation) Add(TEXT("Q2 / Meridian Station"),TEXT("Quantum/Station"),OrbitalStation->GetActorLocation(),StationBeacon);
    if(Quarry) Add(TEXT("Quarry 04 / Core Yard"),TEXT("Quantum/Quarry04"),Quarry->ServicePoint());
    if(Exchange) Add(TEXT("Geological Exchange"),TEXT("Quantum/Exchange"),Exchange->ServicePoint());
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)
    {
        const bool Ridge=It->GetActorLocation().Z>0.;
        Add(Ridge?TEXT("Ridge Crest"):TEXT("Impact Basin"),TEXT("Survey/")+It->GetName(),It->GetActorLocation());
    }
    if(Freight)
        for(const auto& Site:Freight->Sites())
            Add(Site.Code+TEXT(" / ")+Site.Name,TEXT("Freight/")+Site.Code,Site.Pad());
}

const FQuantumBeacon* ASurveyPawn::FindQuantumBeacon(int Id) const
{
    if(Id<=-2 && QuantumBeacons.IsValidIndex(-(Id+2))) return &QuantumBeacons[-(Id+2)];
    if(Id==CityBeacon || Id==StationBeacon)
        return QuantumBeacons.FindByPredicate([Id](const FQuantumBeacon& B){return B.Id==Id;});
    return nullptr;
}

FVector ASurveyPawn::BeaconPosition(int Id) const
{
    if(Id==StationBeacon && OrbitalStation) return OrbitalStation->GetActorLocation();
    if(const auto* B=FindQuantumBeacon(Id)) return B->Position;
    if(FreightWaypoint(Id)) return Marks[Id-20].Fix.Resolve();
    return FVector::ZeroVector;
}

int ASurveyPawn::PlottedBeacon() const
{
    if(Destination==ASurveyOrbitalStation::StationDestination) return StationBeacon;
    if(Destination==1) return CityBeacon;
    if(FindQuantumBeacon(Destination)) return Destination;
    if(Marks.IsValidIndex(Destination-20))
        if(const auto* B=QuantumBeacons.FindByPredicate([&](const FQuantumBeacon& Hit){return Hit.Source==Marks[Destination-20].Source;}))
            return B->Id;
    return INDEX_NONE;
}

void ASurveyPawn::PlotQuantumArrival()
{
    if(DriveTarget==CityBeacon || DriveTarget==StationBeacon){Destination=DriveTarget;return;}
    if(const auto* B=FindQuantumBeacon(DriveTarget)) MarkPosition(B->Label,BeaconPosition(B->Id),B->Source);
}

bool ASurveyPawn::BeaconInRange(const FVector& Target) const
{
    return FVector::DistSquared(ShipPosition(),Target)>=FMath::Square(QuantumMinRangeKm*1.e5);
}

int ASurveyPawn::PickQuantumBeacon(int Cycle)
{
    const FTransform Frame=Ship->GetActorTransform();
    const FVector Eye=Frame.TransformPosition(SurveyVessel::SeatEye), Nose=Frame.GetUnitAxis(EAxis::X);
    if(CycledBeacon!=INDEX_NONE && Nose.Dot(CycleHeading)<FMath::Cos(FMath::DegreesToRadians(.12))) CycledBeacon=INDEX_NONE;
    struct FCandidate { int Id; int64 AngularRank; double Distance; FVector Ray; };
    TArray<FCandidate,TInlineAllocator<16>> Candidates;
    for(const FQuantumBeacon& B:QuantumBeacons)
    {
        const FVector Delta=BeaconPosition(B.Id)-Eye;
        const double Distance=Delta.Size();
        if(Distance<=UE_SMALL_NUMBER) continue;
        const FVector Ray=Delta/Distance;
        const double Cosine=Nose.Dot(Ray);
        if(Cosine>=FMath::Cos(FMath::DegreesToRadians(3.)))
            Candidates.Add({B.Id,FMath::RoundToInt64((1.-Cosine)*1.e12),Distance,Ray});
    }
    CycleChoiceCount=0;
    if(Candidates.IsEmpty()){CycledBeacon=INDEX_NONE;return INDEX_NONE;}
    Candidates.Sort([](const FCandidate& A,const FCandidate& B){
        if(A.AngularRank!=B.AngularRank) return A.AngularRank<B.AngularRank;
        return A.Distance==B.Distance?A.Id<B.Id:A.Distance<B.Distance;
    });
    const auto Best=Candidates[0];
    // Only overlapping sights may be cycled. Sort by identity so small changes in
    // angle never reorder the wheel while the pilot inspects a dense group.
    Candidates.RemoveAll([&](const FCandidate& C){return Best.Ray.Dot(C.Ray)<FMath::Cos(FMath::DegreesToRadians(1.));});
    CycleChoiceCount=Candidates.Num();
    if(CycleChoiceCount==1){CycledBeacon=INDEX_NONE;return Best.Id;}
    if(Cycle==0 && CycledBeacon==INDEX_NONE) return Best.Id;
    Candidates.Sort([](const FCandidate& A,const FCandidate& B){return A.Id<B.Id;});
    int Index=Candidates.IndexOfByPredicate([this](const FCandidate& C){return C.Id==CycledBeacon;});
    if(!Cycle && Index==INDEX_NONE){CycledBeacon=INDEX_NONE;return Best.Id;}
    if(Index==INDEX_NONE) Index=Candidates.IndexOfByPredicate([&](const FCandidate& C){return C.Id==Best.Id;});
    if(Cycle) CycleHeading=Nose;
    CycledBeacon=Candidates[(Index+Cycle+Candidates.Num())%Candidates.Num()].Id;
    return CycledBeacon;
}

bool ASurveyPawn::QuantumAltitudeClear() const
{
    return ShipPosition().Size()>=SurveyTerrain::MeanRadius+QuantumFloorKm*1.e5;
}

bool ASurveyPawn::BeaconAligned() const
{
    if(DriveTarget==INDEX_NONE || AimedBeacon!=DriveTarget) return false;
    const FVector Eye=Ship->GetActorTransform().TransformPosition(SurveyVessel::SeatEye);
    const FVector Direction=(BeaconPosition(DriveTarget)-Eye).GetSafeNormal();
    return Ship->GetActorForwardVector().Dot(Direction)>=FMath::Cos(FMath::DegreesToRadians(3.));
}

int ASurveyPawn::DisplayBeacon() const
{
    if(DrivePhase==EQuantumPhase::Travelling) return DriveTarget;
    if(DrivePhase!=EQuantumPhase::Idle) return AimedBeacon!=INDEX_NONE?AimedBeacon:DriveTarget;
    const int Plotted=PlottedBeacon();
    if(Plotted!=INDEX_NONE) return Plotted;
    return NextQuantumBeacon();
}

int ASurveyPawn::NextQuantumBeacon() const
{
    const FVector City=BeaconPosition(CityBeacon),Station=BeaconPosition(StationBeacon);
    int Target=Destination;
    const FVector P=ShipPosition();
    if(Target!=CityBeacon && Target!=StationBeacon) Target=FVector::DistSquared(P,City)<FVector::DistSquared(P,Station)?StationBeacon:CityBeacon;
    if(FVector::Dist(P,BeaconPosition(Target))<=ReleaseRadius+100. ||
        (Target==LastArrival && FVector::Dist(P,BeaconPosition(Target))<30.e5))
        Target=Target==CityBeacon?StationBeacon:CityBeacon;
    return Target;
}

void ASurveyPawn::StopQuantum()
{
    DrivePhase=EQuantumPhase::Idle;
    DriveTime=0.;
    DriveTarget=INDEX_NONE;
    AimedBeacon=CycledBeacon=INDEX_NONE;
    HoldB=0.;
    CalibrationTime=HoldLaunch=0.;
    bLaunchArmed=false;
}

bool ASurveyPawn::TickQuantum(bool Held,bool HeldLaunch,int Cycle,float Dt)
{
    if(!Held){HoldB=0.;bHoldConsumed=false;}
    if(!bFlying){StopQuantum();return false;}
    if(Held && !bHoldConsumed && (HoldB+=Dt)>=1.)
    {
        bHoldConsumed=true;
        if(DrivePhase!=EQuantumPhase::Idle)
        {
            StopQuantum();
            Report(TEXT("Quantum drive cancelled"));
            return false;
        }
        if(QuantumBeacons.IsEmpty()){Report(TEXT("Beacon signal unavailable"));return false;}
        DriveTarget=PlottedBeacon();
        DrivePhase=EQuantumPhase::Calibrating;
        DriveTime=0.;
    }
    if(DrivePhase==EQuantumPhase::Idle) return false;
    if(DrivePhase!=EQuantumPhase::Travelling)
    {
        AimedBeacon=PickQuantumBeacon(Cycle);
        if(AimedBeacon!=INDEX_NONE && AimedBeacon!=DriveTarget && QuantumAltitudeClear() && BeaconInRange(BeaconPosition(AimedBeacon)))
        {
            DriveTarget=AimedBeacon;
            DrivePhase=EQuantumPhase::Calibrating;
            CalibrationTime=HoldLaunch=0.;
            bLaunchArmed=false;
        }
        if(DriveTarget==INDEX_NONE) return false;
    }
    const FVector Target=BeaconPosition(DriveTarget);
    if(Target.IsNearlyZero()){StopQuantum();Report(TEXT("Beacon signal lost"));return false;}
    if(DrivePhase!=EQuantumPhase::Travelling && (!QuantumAltitudeClear() || !BeaconInRange(Target)))
    {
        CalibrationTime=HoldLaunch=0.; bLaunchArmed=false;
        DrivePhase=EQuantumPhase::Calibrating;
        return false;
    }
    if(DrivePhase==EQuantumPhase::Calibrating)
    {
        if(BeaconAligned()) CalibrationTime=FMath::Min(CalibrationSeconds,CalibrationTime+Dt);
        if(CalibrationTime>=CalibrationSeconds)
        {
            DrivePhase=EQuantumPhase::Ready;
            bLaunchArmed=!HeldLaunch;
        }
        return false; // Keep manual flight and mouse aiming available throughout preparation.
    }
    if(DrivePhase==EQuantumPhase::Ready)
    {
        if(!HeldLaunch) bLaunchArmed=true;
        if(!HeldLaunch || !BeaconAligned() || !bLaunchArmed){HoldLaunch=0.;return false;}
        HoldLaunch+=Dt;
        if(HoldLaunch<1.) return false;
        DrivePhase=EQuantumPhase::Travelling;
        DriveTime=0.;
        DriveStartDistance=FVector::Distance(ShipPosition(),Target);
        PlotQuantumArrival();
    }

    DriveTime+=Dt;
    const FVector Start=ShipPosition();
    const double Remaining=FVector::Distance(Start,Target)-ReleaseRadius;

    const FVector Direction=RouteDirection(Start,Target);
    // Accelerate over two seconds. Limit the final approach, but keep enough
    // closing speed to intercept an orbiting beacon.
    const double Speed=FMath::Min(FMath::Lerp(2.e5,30.e5,FMath::Clamp(DriveTime/2.,0.,1.)),
        6.e5+Remaining*.6);
    const double Step=FMath::Clamp(Remaining,0.,Speed*FMath::Min(double(Dt),.1));
    const FVector End=Start+Direction*Step;
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(QuantumFlight),false,this);
    Query.AddIgnoredActor(Ship);
    if(End.Size()<SurveyTerrain::GroundRadius(End)+160. ||
        GetWorld()->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,ECC_GameTraceChannel1,
            FCollisionShape::MakeSphere(160.f),Query))
    {
        StopQuantum();Report(TEXT("Quantum interrupted / route obstructed"));return true;
    }
    // Slew the cockpit down the track without a singular look-at at zenith.
    const FQuat Old=Ship->GetActorQuat();
    const FQuat Facing=FQuat::FindBetweenNormals(Old.GetForwardVector(),Direction)*Old;
    const FQuat Frame=FQuat::Slerp(Old,Facing,1.-FMath::Exp(-Dt*4.)).GetNormalized();
    SetActorLocationAndRotation(End,Frame);
    Ship->SetActorLocationAndRotation(End,Frame);
    SetDeckStatus(EDeckStatus::Flight);
    FlightSpeedMS=Step/(100.*FMath::Max(double(Dt),1.e-6));
    VerticalSpeed=(End.Size()-Start.Size())/(100.*FMath::Max(double(Dt),1.e-6));
    if(FVector::Distance(End,Target)<=ReleaseRadius+10.)
    {LastArrival=DriveTarget;StopQuantum();Report(TEXT("Quantum complete / manual flight"));}
    return true;
}
