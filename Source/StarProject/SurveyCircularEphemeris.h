#pragma once

#include "CoreMinimal.h"
#include <cmath>

// Caller-supplied circular, coplanar orbits in a right-handed inertial system.
// This read-only research model has no clock, body catalog, or gameplay transform.
namespace SurveyEphemeris
{
constexpr double TwoPi = 6.283185307179586476925286766559;

struct FCircularOrbit
{
    double RadiusKm, OrbitPeriodS, SiderealPeriodS;
    double ObliquityDeg, PoleLongitudeDeg, OrbitPhaseDeg, SpinPhaseDeg;
};

struct FFrame
{
    FVector CenterKm, CenterVelocityKmS, X, Y, Z, AngularVelocityRadS;

    FVector ToInertialVector(const FVector& Local) const
    {
        return Local.X * X + Local.Y * Y + Local.Z * Z;
    }
    FVector ToBodyVector(const FVector& Inertial) const
    {
        return FVector(Inertial.Dot(X), Inertial.Dot(Y), Inertial.Dot(Z));
    }
    // Site offset from the body centre in body-fixed km; star at inertial origin.
    bool StellarDirection(const FVector& SiteKm, FVector& Direction) const
    {
        const FVector Toward = ToBodyVector(-CenterKm) - SiteKm;
        const double Length = Toward.Size();
        if (!(Length > 0.) || !std::isfinite(Length)) return false;
        Direction = Toward / Length;
        return true;
    }
};

inline bool Evaluate(const FCircularOrbit& Orbit, double Seconds, FFrame& Out)
{
    if (!(Orbit.RadiusKm > 0.) || !(Orbit.OrbitPeriodS > 0.) || !(Orbit.SiderealPeriodS > 0.)
        || !std::isfinite(Seconds) || !std::isfinite(Orbit.RadiusKm) || !std::isfinite(Orbit.OrbitPeriodS)
        || !std::isfinite(Orbit.SiderealPeriodS) || !std::isfinite(Orbit.ObliquityDeg)
        || !std::isfinite(Orbit.PoleLongitudeDeg) || !std::isfinite(Orbit.OrbitPhaseDeg)
        || !std::isfinite(Orbit.SpinPhaseDeg) || Orbit.ObliquityDeg < 0. || Orbit.ObliquityDeg > 180.)
        return false;

    // Reduce before multiplying by 2 pi to retain sub-rotation phase at long epochs.
    const auto Phase = [Seconds](double Period, double EpochDeg)
    {
        return TwoPi * (std::remainder(Seconds, Period) / Period + std::remainder(EpochDeg, 360.) / 360.);
    };
    const double Longitude = std::remainder(Orbit.PoleLongitudeDeg, 360.) * (TwoPi / 360.);
    const double Tilt = Orbit.ObliquityDeg * (TwoPi / 360.);
    const double OrbitalPhase = Phase(Orbit.OrbitPeriodS, Orbit.OrbitPhaseDeg);
    const double Spin = Phase(Orbit.SiderealPeriodS, Orbit.SpinPhaseDeg);
    const FVector EquatorialX(std::cos(Longitude) * std::cos(Tilt), std::sin(Longitude) * std::cos(Tilt), -std::sin(Tilt));
    const FVector EquatorialY(-std::sin(Longitude), std::cos(Longitude), 0.);
    FFrame Result;
    Result.X = std::cos(Spin) * EquatorialX + std::sin(Spin) * EquatorialY;
    Result.Y = -std::sin(Spin) * EquatorialX + std::cos(Spin) * EquatorialY;
    Result.Z = FVector::CrossProduct(EquatorialX, EquatorialY);
    Result.CenterKm = FVector(std::cos(OrbitalPhase), std::sin(OrbitalPhase), 0.) * Orbit.RadiusKm;
    Result.CenterVelocityKmS = FVector(-std::sin(OrbitalPhase), std::cos(OrbitalPhase), 0.)
        * ((Orbit.RadiusKm / Orbit.OrbitPeriodS) * TwoPi);
    Result.AngularVelocityRadS = Result.Z * (TwoPi / Orbit.SiderealPeriodS);
    if (Result.CenterVelocityKmS.ContainsNaN() || Result.AngularVelocityRadS.ContainsNaN()) return false;
    Out = Result;
    return true;
}
}
