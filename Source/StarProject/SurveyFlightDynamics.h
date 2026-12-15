#pragma once

#include "CoreMinimal.h"

struct FSurveyEnvironment;

namespace SurveyFlight
{
    struct FShipModel
    {
        double DryMassKg = 6000.;
        FVector MaxThrustN = FVector(2640000.);
        double CounterThrustRatio = 2.;
        double ReferenceAreaM2 = 14.;
        double DragCoefficient = .34;
        FVector InertiaKgM2 = FVector(27000.,163000.,171000.);
        FVector TorqueNm = FVector(190851.75,17069320.,17907077.);
        bool FreeFlight = false;
        static FShipModel Load();
        double Mass(double CargoKg) const { return DryMassKg + FMath::Max(0., CargoKg); }
        FVector Inertia(double CargoKg) const;
    };

    struct FCommand
    {
        FVector Direction = FVector::ZeroVector;
        FVector Opposed = FVector::ZeroVector;
        bool Boost = false;
        bool Precision = false;
    };

    struct FStep
    {
        FVector TravelM = FVector::ZeroVector;
        FVector VelocityMS = FVector::ZeroVector;
        FVector ThrustN = FVector::ZeroVector;
        FVector DragN = FVector::ZeroVector;
        FVector GravityN = FVector::ZeroVector;
    };

    // Velocity, wind and force vectors use the planet-relative frame, in SI.
    FStep Integrate(const FShipModel& Model, double CargoKg, const FSurveyEnvironment& Environment,
                    FQuat Attitude, FVector VelocityMS, const FCommand& Controls, double Seconds);
    FVector Turn(const FShipModel& Model, double CargoKg, FVector& RatesRadS, FVector AimRad,
                 int Bank, bool OpposedBank, double Seconds);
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

    FVector Thrust(FVector& Velocity,FVector Input,double LimitMS,bool Boost,bool Precision,double Dt,
                   FVector OpposedKeys=FVector::ZeroVector);
    double Roll(double& Rate,int Input,double Dt,bool OpposedKeys=false);

    struct FQuantumAlignment
    {
        static FQuantumAlignment Plan(const FQuat& Hull,const FVector& DepartureDirection);
        double Progress(double Seconds) const;
        FQuat Attitude(double Seconds) const;
        double Duration=0.;
    private:
        FQuat Start=FQuat::Identity;
        FVector LocalAxis=FVector::UpVector;
        double Angle=0.;
    };

    struct FQuantumArc
    {
        FVector Start=FVector::ZeroVector,End=FVector::ZeroVector;
        FVector Radial=FVector::UpVector,Tangent=FVector::ForwardVector;
        double Angle=0.,Crown=0.,Duration=12.;
        static FQuantumArc Plan(FVector From,FVector Beacon,double PlanetRadius,double Release);
        static FQuantumArc Planetary(FVector From,FVector To,FVector Center,double Radius,double Release);
        static FQuantumArc Transfer(FVector From,FVector To,FVector StartCenter,double StartRadius,
                                    FVector EndCenter,double EndRadius,FVector North,double StarRadius);
        bool IsTransfer() const { return !TransferPoints.IsEmpty(); }
        double NextCorner(double Fraction) const;
        void ClearStation(FVector Center,double Radius,FVector StationAxis);
        FVector Position(double DistanceFraction) const;
        FVector Direction(double DistanceFraction) const;
        double LengthCm() const;
    private:
        FVector Bypass=FVector::ZeroVector;
        FVector Origin=FVector::ZeroVector;
        TArray<FVector> TransferPoints;
        double Entry=0.,Exit=1.;
        double BypassWeight(double U,double& Derivative) const;
        void CacheArcLengths();
        TArray<double> ArcLengths;
        FVector PointAtParameter(double U) const;
        double ParameterAtDistance(double Fraction) const;
    };
}
