#include "SurveyFlightDynamics.h"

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
    }
    const double Length=R.Angle>0. ? FVector2D(R.Angle*.5*(From.Size()+R.End.Size()),R.End.Size()-From.Size()).Size() : Segment.Size();
    R.Duration=FMath::Lerp(10.3,14.6,FMath::Clamp(Length/(PlanetRadius*PI),0.,1.));
    return R;
}

double FQuantumArc::Progress(double Fraction)
{
    const double T=FMath::Clamp(Fraction,0.,1.);
    return T*T*T*(10.+T*(-15.+6.*T));
}

FVector FQuantumArc::Position(double U) const
{
    if(U<=0.) return Start;
    if(U>=1.) return End;
    if(Angle<=UE_DOUBLE_SMALL_NUMBER) return FMath::Lerp(Start,End,U);
    const double H=FMath::Lerp(Start.Size(),End.Size(),U)+Crown*FMath::Square(FMath::Sin(UE_DOUBLE_PI*U));
    return H*(Radial*FMath::Cos(Angle*U)+Tangent*FMath::Sin(Angle*U));
}

FVector FQuantumArc::Direction(double U) const
{
    if(Angle<=UE_DOUBLE_SMALL_NUMBER) return (End-Start).GetSafeNormal();
    const double A=Angle*U,C=FMath::Cos(A),S=FMath::Sin(A);
    const double H=FMath::Lerp(Start.Size(),End.Size(),U)+Crown*FMath::Square(FMath::Sin(UE_DOUBLE_PI*U));
    const double Slope=End.Size()-Start.Size()+Crown*UE_DOUBLE_PI*FMath::Sin(2.*UE_DOUBLE_PI*U);
    return ((Radial*C+Tangent*S)*Slope+(Tangent*C-Radial*S)*(Angle*H)).GetSafeNormal();
}
}
