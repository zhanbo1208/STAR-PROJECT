#include "SurveyFlightDynamics.h"
#include "Algo/BinarySearch.h"

namespace SurveyFlight
{
FVector Thrust(FVector& Velocity,FVector Input,double LimitMS,bool Boost,bool Precision,double Dt)
{
    const double Thin=FMath::Clamp((LimitMS-290.)/710.,0.,1.);
    const FVector Target=Input.GetClampedToMaxSize(1.)*(Precision?250.:Boost?100.*LimitMS:4200.);
    const bool Accelerating=Boost && !Precision && Target.Dot(Velocity)>=0. && Target.SizeSquared()>Velocity.SizeSquared();
    const bool Fast=Velocity.SizeSquared()>FMath::Square(4200.);
    const double Rate=Accelerating ? FMath::Lerp(5500.,33000.,Thin) :
        Fast ? FMath::Lerp(19500.,6400.,Thin) : FMath::Lerp(42000.,21000.,Thin);
    return Slew(Velocity,Target,Rate,Dt);
}

double Roll(double& Rate,int Input,double Dt)
{
    return Slew(Rate,Input*90.,Input?405.:185.,Dt);
}

FQuantumArc FQuantumArc::Plan(FVector From,FVector Beacon,double PlanetRadius,double Release)
{
    FQuantumArc R;
    R.Start=From;
    const FVector Direct=(Beacon-From).GetSafeNormal();
    R.End=Beacon-Release*Direct;
    const FVector Segment=R.End-From;
    const FVector Closest=From+Segment*FMath::Clamp(-From.Dot(Segment)/FMath::Max(1.,Segment.SizeSquared()),0.,1.);
    const double Floor=FMath::Min(From.Size(),PlanetRadius+8.e5);
    if(Closest.Size()<Floor-1.)
    {
        R.Radial=From.GetSafeNormal();
        const FVector To=Beacon.GetSafeNormal();
        R.End=Beacon+To*Release;
        R.Tangent=FVector::VectorPlaneProject(To,R.Radial);
        const double TangentLength=R.Tangent.Size();
        if(TangentLength>1.e-14)
            R.Tangent/=TangentLength;
        else
        {
            FVector Spare;
            R.Radial.FindBestAxisVectors(R.Tangent,Spare);
        }
        R.Angle=FMath::Atan2((R.Radial^To).Size(),R.Radial.Dot(To));
        R.Crown=FMath::Min(PlanetRadius*.045,PlanetRadius*R.Angle*.08);

        R.CacheArcLengths();
    }
    const double Length=R.Angle>0. ? FVector2D(R.Angle*.5*(From.Size()+R.End.Size()),R.End.Size()-From.Size()).Size() : Segment.Size();
    R.Duration=FMath::Lerp(10.3,14.6,FMath::Clamp(Length/(PlanetRadius*PI),0.,1.));
    return R;
}

void FQuantumArc::ClearStation(FVector Center,double Radius,FVector StationAxis)
{
    // A planet-clear straight departure can still pass through the orbital
    // ring on the way down. Use the actual station envelope in world space.
    if(Angle>UE_DOUBLE_SMALL_NUMBER || Start.Equals(End))return;
    const FVector Delta=End-Start;
    const double T=(Center-Start).Dot(Delta)/Delta.SizeSquared();
    if(T<=0. || T>=1.)return;
    const FVector Away=Start+Delta*T-Center;
    if(Away.SizeSquared()>=Radius*Radius)return;
    const double Half=FMath::Sqrt((Radius*Radius-Away.SizeSquared())/Delta.SizeSquared());
    if(T-Half<=0. || T+Half>=1.)return;
    Entry=T-Half;Exit=T+Half;
    FVector Side=Away.GetSafeNormal();
    if(Side.IsNearlyZero())
    {
        const FVector Unit=Delta.GetSafeNormal();
        Side=FVector::VectorPlaneProject(StationAxis,Unit).GetSafeNormal();
        if(Side.IsNearlyZero()){FVector Spare;Unit.FindBestAxisVectors(Side,Spare);}
    }
    Bypass=Side*(Radius-Away.Size());
    CacheArcLengths();
}

double FQuantumArc::BypassWeight(double U,double& Derivative) const
{
    Derivative=0.;
    if(Bypass.IsZero())return 0.;
    if(U>=Entry && U<=Exit)return 1.;
    const double Span=U<Entry?Entry:Exit-1.;
    const double T=(U<Entry?U:U-1.)/Span;
    Derivative=6.*T*(1.-T)/Span;
    return T*T*(3.-2.*T);
}

void FQuantumArc::CacheArcLengths()
{
    // Both a planetary arc and a station detour can vary in speed with the curve parameter.
    constexpr int32 Segments=128;
    ArcLengths.Reset(Segments+1);
    ArcLengths.Add(0.);
    FVector Previous=Start;
    for(int32 I=1;I<=Segments;++I)
    {
        const FVector Point=PointAtParameter(double(I)/Segments);
        ArcLengths.Add(ArcLengths.Last()+FVector::Dist(Previous,Point));
        Previous=Point;
    }
}

double FQuantumArc::LengthCm() const
{
    return ArcLengths.IsEmpty()?FVector::Dist(Start,End):ArcLengths.Last();
}

double FQuantumArc::ParameterAtDistance(double Fraction) const
{
    Fraction=FMath::Clamp(Fraction,0.,1.);
    if(ArcLengths.IsEmpty() || Fraction==0. || Fraction==1.) return Fraction;
    const double Distance=Fraction*ArcLengths.Last();
    const int32 Next=Algo::LowerBound(ArcLengths,Distance);
    const int32 Prev=Next-1;
    const double Within=(Distance-ArcLengths[Prev])/(ArcLengths[Next]-ArcLengths[Prev]);
    return (Prev+Within)/(ArcLengths.Num()-1);
}

FVector FQuantumArc::Position(double DistanceFraction) const
{
    return PointAtParameter(ParameterAtDistance(DistanceFraction));
}

FVector FQuantumArc::PointAtParameter(double U) const
{
    if(U<=0.) return Start;
    if(U>=1.) return End;
    if(Angle<=UE_DOUBLE_SMALL_NUMBER)
    {
        double Slope;
        return FMath::Lerp(Start,End,U)+Bypass*BypassWeight(U,Slope);
    }
    const double H=FMath::Lerp(Start.Size(),End.Size(),U)+Crown*FMath::Square(FMath::Sin(UE_DOUBLE_PI*U));
    return H*(Radial*FMath::Cos(Angle*U)+Tangent*FMath::Sin(Angle*U));
}

FVector FQuantumArc::Direction(double DistanceFraction) const
{
    const double U=ParameterAtDistance(DistanceFraction);
    if(Angle<=UE_DOUBLE_SMALL_NUMBER)
    {
        double Slope;BypassWeight(U,Slope);
        return (End-Start+Bypass*Slope).GetSafeNormal();
    }
    const double A=Angle*U,C=FMath::Cos(A),S=FMath::Sin(A);
    const double H=FMath::Lerp(Start.Size(),End.Size(),U)+Crown*FMath::Square(FMath::Sin(UE_DOUBLE_PI*U));
    const double Slope=End.Size()-Start.Size()+Crown*UE_DOUBLE_PI*FMath::Sin(2.*UE_DOUBLE_PI*U);
    return ((Radial*C+Tangent*S)*Slope+(Tangent*C-Radial*S)*(Angle*H)).GetSafeNormal();
}
}
