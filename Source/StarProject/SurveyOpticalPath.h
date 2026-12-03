#pragma once

#include "SurveyWeather.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>

namespace SurveyAtmosphere
{
enum class EGreenPathStatus { Integrated, BelowDatum, InvalidInput, InvalidExtinction };
inline constexpr int32 MaxGreenPathPanels = 512;

struct FGreenPathResult
{
    EGreenPathStatus Status = EGreenPathStatus::InvalidInput;
    double GreenOpticalDepth = 0., Transmission = 0., InAtmosphereKm = 0.;
    int32 Samples = 0;
};

// Fixed snapshot, straight segment in body-centred km. The callback returns local
// green extinction per km, including both Rayleigh and regional aerosol extinction.
// Integrated includes a vacuum path. Optical outputs are valid only in that state.
template<class TSampleGreenPerKm>
FGreenPathResult IntegrateGreenPathKm(const FVector& StartKm, const FVector& EndKm,
    double DatumRadiusKm, double OpticalHeightKm, int32 Panels, TSampleGreenPerKm&& ExtinctionAtKm)
{
    FGreenPathResult Result;
    const double OuterRadius = DatumRadiusKm + OpticalHeightKm;
    const FVector Delta = EndKm - StartKm;
    const double Length = Delta.Size();
    const double StartRadius = StartKm.Size(), EndRadius = EndKm.Size();
    if (!(DatumRadiusKm > 0.) || !(OpticalHeightKm >= 0.) || !std::isfinite(OuterRadius)
        || !std::isfinite(Length) || !std::isfinite(StartRadius) || !std::isfinite(EndRadius)
        || Panels < 1 || Panels > MaxGreenPathPanels)
        return Result;

    const FVector Axis = Length > 0. ? Delta / Length : FVector::ZeroVector;
    const double StartS = StartKm.Dot(Axis), EndS = EndKm.Dot(Axis);
    // Coordinates along the line are relative to closest approach to the centre.
    // This also avoids subtracting two large squared lengths for a distant orbital ray.
    const FVector& NearerEndpoint = StartRadius <= EndRadius ? StartKm : EndKm;
    const FVector Foot = FVector::CrossProduct(Axis, FVector::CrossProduct(NearerEndpoint, Axis));
    const double Impact = Foot.Size();
    const double Closest = Length == 0. || StartS >= 0. ? StartRadius : (EndS <= 0. ? EndRadius : Impact);
    const double TangencyTolerance = 16. * std::numeric_limits<double>::epsilon()
        * std::max(DatumRadiusKm, std::min(StartRadius, EndRadius));
    // Extreme source/receiver distances can erase an entire limb offset in double
    // precision. Reject a geometry whose coordinate uncertainty exceeds 1 ppm of R.
    if (TangencyTolerance > 1.e-6 * DatumRadiusKm) return Result;
    if (Closest < DatumRadiusKm - TangencyTolerance)
    {
        Result.Status = EGreenPathStatus::BelowDatum;
        return Result;
    }
    Result.Status = EGreenPathStatus::Integrated;
    Result.Transmission = 1.;
    if (Length == 0. || Impact >= OuterRadius || OpticalHeightKm == 0.) return Result;

    const double HalfChord = std::sqrt((OuterRadius - Impact) * (OuterRadius + Impact));
    const double Enter = std::max(StartS, -HalfChord), Exit = std::min(EndS, HalfChord);
    if (Enter >= Exit) return Result;

    Result.InAtmosphereKm = Exit - Enter;
    const double Width = Result.InAtmosphereKm / Panels;
    const double Offset = .5 * Width / std::sqrt(3.);
    double Tau = 0.;
    for (int32 Panel = 0; Panel < Panels; ++Panel)
    {
        const double Mid = Enter + (Panel + .5) * Width;
        for (double Node : {Mid - Offset, Mid + Offset})
        {
            const double Beta = ExtinctionAtKm(Foot + Axis * Node);
            ++Result.Samples;
            Tau += .5 * Width * Beta;
            if (!(Beta >= 0.) || !std::isfinite(Tau))
            {
                Result.Status = EGreenPathStatus::InvalidExtinction;
                Result.Transmission = 0.;
                return Result;
            }
        }
    }
    Result.GreenOpticalDepth = Tau;
    Result.Transmission = std::exp(-Tau);
    return Result;
}

inline FGreenPathResult SampleWeatherGreenPathKm(const FPlanet& Profile, const SurveyWeather::FGlobe& Globe,
    double NativeDustScale, const FVector& StartKm, const FVector& EndKm, int32 Panels)
{
    if (!std::isfinite(NativeDustScale) || NativeDustScale < 0. || Globe.CellCount() == 0) return {};
    const double HeightKm = SampleOptics(Profile, 0., 0.).TopKm();
    return IntegrateGreenPathKm(StartKm, EndKm, Profile.RadiusKm, HeightKm, Panels, [&](const FVector& P)
    {
        const double RadiusKm = P.Size();
        const double DustDepth = Globe.Read(P / RadiusKm).DustDepth;
        return SampleOptics(Profile, 1000. * (RadiusKm - Profile.RadiusKm),
            DustDepth * NativeDustScale).GreenExtinctionPerKm();
    });
}
}
