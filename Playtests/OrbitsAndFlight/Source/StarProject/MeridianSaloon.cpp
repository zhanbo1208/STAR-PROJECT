#include "SurveyPort.h"
#include "CivilShiftCrew.h"
#include "FieldworkDepth.h"
#include "SurveyArt.h"
#include "Components/SpotLightComponent.h"

void ASurveyPort::FitObservationCar()
{
    auto Fit=[&](const TCHAR* Asset,const TCHAR* Depth,FVector Centre=FVector::ZeroVector,float Yaw=0.f)
    {
        auto* Part=SurveyArt::Attach(*this,TEXT("Fieldwork"),Asset,Centre,FVector::OneVector,Yaw);
        if(Part)
        {
            Part->SetMobility(EComponentMobility::Movable);
            Part->AttachToComponent(Car,FAttachmentTransformRules::KeepRelativeTransform);
            Part->SetCullDistance(19900.f);
            FieldworkDepth::Companion(Part,Depth);
        }
        return Part;
    };
    RailDistances.Reset(Spans+1);
    RailDatums.Reset(Spans+1);
    for(int32 Knot=0;Knot<=Spans;++Knot)
    {
        RailDatums.Add(RailPoint(Knot));
        const double Travel=Knot==0?0.:RailDistances.Last()+FVector::Dist(RailDatums[Knot-1],RailDatums[Knot]);
        RailDistances.Add(Travel);
    }
    for(int32 Set=0;Set<4;++Set)
        RunningGear.Add(Fit(TEXT("ExpressAxle"),TEXT("WheelOccluder")));
    for(int32 End=0;End<2;++End)
        RunningGear.Add(Fit(TEXT("ExpressBolster"),TEXT("BolsterOccluder")));
    Fit(TEXT("SaloonTrack"),TEXT("DoorTrackOccluder"));
    Fit(TEXT("VestibuleCeiling"),TEXT("LightCoveOccluder"));
    for(double Side:{-1.,1.})
        SaloonLeaves.Add(Fit(TEXT("SaloonLeaf"),TEXT("LeafOccluder"),FVector(Side*163.6,182.6,0.)));
    Fit(TEXT("ExpressBaggage"),nullptr,FVector(-372.,-95.5,336.5),4.f);
    Fit(TEXT("ExpressBaggage"),nullptr,FVector(509.,95.5,336.5),176.f);
    Fit(TEXT("ExpressBaggage"),nullptr,FVector(568.,95.5,336.5),180.f);
    // Forward-facing seats inside the existing occupied strips. Local Z is
    // measured to the actual 1.29 m boot contact plane, before car banking.
    UCivilShiftCrew::Install(*this,ESurveyBody::Meridian,FVector(4.618,-1.05,1.29),0.,ECivilWork::Passenger,1.72,Car);
    UCivilShiftCrew::Install(*this,ESurveyBody::Meridian,FVector(-4.632,1.05,1.29),0.,ECivilWork::Passenger,9.35,Car);

    auto Pool=[&](FVector Position,FVector Aim,float Lumens,float Radius,float Angle)
    {
        auto* Lamp=NewObject<USpotLightComponent>(this);
        Lamp->SetupAttachment(Car);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetRelativeLocationAndRotation(Position,Aim.Rotation());
        Lamp->SetLightColor(FLinearColor(1.f,.745f,.486f));
        Lamp->IntensityUnits=ELightUnits::Lumens;
        Lamp->SetIntensity(Lumens);
        Lamp->SetAttenuationRadius(Radius);
        Lamp->SetInnerConeAngle(Angle*.47f);
        Lamp->SetOuterConeAngle(Angle);
        Lamp->SetSourceRadius(10.f);
        Lamp->SetSoftSourceRadius(19.f);
        Lamp->SetCastShadows(false);
        Lamp->SetMaxDrawDistance(9600.f);
        AddInstanceComponent(Lamp);
        Lamp->RegisterComponent();
    };
    for(double S:{-1.,1.})
    {
        Pool(FVector(S*54.4,138.4,349.7),FVector(-S*.19,.18,-1.),21.f,291.f,43.f);
        Pool(FVector(S*520.,-S*76.8,370.5),FVector(-S*.35,S*.16,-1.),42.f,304.f,53.f);
        Pool(FVector(S*204.,S*76.8,370.5),FVector(0.,-S*.43,-1.),33.f,313.f,57.f);
    }
}


// Placement follows the installed piecewise linear rail, in port-local metres.
// Trip acceleration banks the cabin around its longitudinal centreline. Each
// journal stays 427 mm above the rail head irrespective of that roll.
void ASurveyPort::PositionRunningGear(double Index)
{
    if(RailDistances.Num()!=Spans+1 || RunningGear.Num()!=6)return;
    const int32 Current=FMath::Clamp(FMath::FloorToInt(Index),0,Spans-1);
    const double Travel=FMath::Lerp(RailDistances[Current],RailDistances[Current+1],Index-Current);
    auto OnRail=[this,Current](double D)
    {
        int32 Span=Current;
        while(Span>0 && D<RailDistances[Span])--Span;
        while(Span<Spans-1 && D>RailDistances[Span+1])++Span;
        // The first and last spans have a 25 m straight continuation.
        const double U=(D-RailDistances[Span])/(RailDistances[Span+1]-RailDistances[Span]);
        return FMath::Lerp(RailDatums[Span],RailDatums[Span+1],U);
    };
    constexpr double Stations[]={-7.11,-5.29,5.29,7.11,-6.2,6.2};
    const FTransform Body=Car->GetRelativeTransform();
    for(int32 Piece=0;Piece<6;++Piece)
    {
        auto* Part=RunningGear[Piece].Get();
        if(!Part)continue;
        const double D=Travel+Stations[Piece];
        const bool Axle=Piece<4;
        const double Wheelbase=Axle?.47:.91;
        const FVector Front=OnRail(D+Wheelbase),Rear=OnRail(D-Wheelbase);
        const FQuat Frame=FRotationMatrix::MakeFromXZ(Front-Rear,FVector::ZAxisVector).ToQuat();
        FVector P=Axle?OnRail(D)+Frame.GetUpVector()*.430:(Front+Rear)*.5;
        // Absolute distance, so mid-trip save restore, timetable skip, return
        // and individual inspection frames all agree to the same angle.
        const FQuat Orientation=Axle?Frame*FQuat(FVector::YAxisVector,
            FMath::Fmod(D/.427,2.*UE_PI)):Frame;
        const FTransform Local=FTransform(Orientation,P*100.).GetRelativeTransform(Body);
        Part->SetRelativeLocationAndRotation(Local.GetLocation(),Local.GetRotation());
    }
}
