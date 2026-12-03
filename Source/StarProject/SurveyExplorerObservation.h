#pragma once

#include "SurveyOpticalPath.h"

// A read-only report for an explorer observing a target in the same body frame.
// Coordinates are centimetres from the reference sphere centre. Call on the
// game thread so both endpoints and the optical integral see one weather tick.
namespace SurveyExplorer
{
struct FLegObservation
{
    double WeatherSeconds = 0., LengthKm = 0.;
    SurveyWeather::FReading ObserverWeather{}, TargetWeather{};
    bool HasBearing = false;
    double TailwindMS = 0., RightWindMS = 0.;
    SurveyAtmosphere::FGreenPathResult SightLine{};
};

// Point(PositionCm, Reading, CompletedWeatherSeconds) and Path(Acm, Bcm)
// are pure queries. BelowDatum is reported explicitly in SightLine.Status.
template<class TPoint, class TPath>
bool ObserveLeg(const FVector& ObserverCm, const FVector& TargetCm, TPoint&& Point, TPath&& Path,
    FLegObservation& Out)
{
    const double ObserverRadius = ObserverCm.Size(), TargetRadius = TargetCm.Size();
    if (!(ObserverRadius > 0.) || !(TargetRadius > 0.)
        || !std::isfinite(ObserverRadius) || !std::isfinite(TargetRadius)) return false;
    FLegObservation Result;
    double TargetTime = 0.;
    if (!Point(ObserverCm, Result.ObserverWeather, Result.WeatherSeconds)
        || !Point(TargetCm, Result.TargetWeather, TargetTime)
        || !std::isfinite(TargetTime) || Result.WeatherSeconds != TargetTime) return false;

    Result.SightLine = Path(ObserverCm, TargetCm);
    using EPath = SurveyAtmosphere::EGreenPathStatus;
    if (Result.SightLine.Status != EPath::Integrated && Result.SightLine.Status != EPath::BelowDatum)
        return false;
    const FVector Up = ObserverCm / ObserverRadius, Delta = TargetCm - ObserverCm;
    const double LengthCm = Delta.Size();
    if (!std::isfinite(LengthCm)) return false;
    Result.LengthKm = LengthCm * 1.e-5;
    const FVector Horizontal = FVector::VectorPlaneProject(Delta, Up);
    const double HorizontalCm = Horizontal.Size();
    // Suppress arbitrary bearings from subtraction noise for radial or zero legs.
    const double ResolutionCm = std::max(1.e-6, 32. * std::numeric_limits<double>::epsilon()
        * std::max(ObserverRadius, TargetRadius));
    if (HorizontalCm > ResolutionCm)
    {
        const FVector Forward = Horizontal / HorizontalCm;
        Result.HasBearing = true;
        Result.TailwindMS = Result.ObserverWeather.Wind.Dot(Forward);
        Result.RightWindMS = Result.ObserverWeather.Wind.Dot(FVector::CrossProduct(Forward, Up));
    }
    Out = Result;
    return true;
}
}
