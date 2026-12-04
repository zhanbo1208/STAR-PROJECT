#pragma once

#include "CoreMinimal.h"

namespace SurveyFlight
{
    // Integrate the ramp and the part of the frame spent at the target speed separately.
    template<typename T>
    T Slew(T& Current,const T& Target,double Rate,double Dt)
    {
        const T Change=Target-Current;
        double Distance;
        if constexpr (std::is_arithmetic_v<T>) Distance=FMath::Abs(Change);
        else Distance=Change.Size();
        if(Distance<=UE_DOUBLE_SMALL_NUMBER || Dt<=0.) return Current*Dt;
        const double Ramp=FMath::Min(Dt,Distance/Rate);
        const T Next=Ramp<Dt ? Target : Current+Change*(Rate*Ramp/Distance);
        const T Travel=(Current+Next)*(.5*Ramp)+Next*(Dt-Ramp);
        Current=Next;
        return Travel;
    }

    FVector Thrust(FVector& Velocity,FVector Input,double LimitMS,bool Boost,bool Precision,double Dt);
    double Roll(double& Rate,int Input,double Dt);

    struct FQuantumArc
    {
        FVector Start=FVector::ZeroVector,End=FVector::ZeroVector;
        FVector Radial=FVector::UpVector,Tangent=FVector::ForwardVector;
        double Angle=0.,Crown=0.,Duration=12.;
        static FQuantumArc Plan(FVector From,FVector Beacon,double PlanetRadius,double Release);
        void ClearStation(FVector Center,double Radius,FVector StationAxis);
        FVector Position(double DistanceFraction) const;
        FVector Direction(double DistanceFraction) const;
        double LengthCm() const;
    private:
        FVector Bypass=FVector::ZeroVector;
        double Entry=0.,Exit=1.;
        double BypassWeight(double U,double& Derivative) const;
        void CacheArcLengths();
        TArray<double> ArcLengths;
        FVector PointAtParameter(double U) const;
        double ParameterAtDistance(double Fraction) const;
    };
}
