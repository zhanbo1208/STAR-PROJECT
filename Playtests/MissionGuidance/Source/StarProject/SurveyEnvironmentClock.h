#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SurveyEnvironment
{
// Integer step numbers are authoritative across saves. Substep time and unprocessed
// catch-up time share one accumulator so a long frame never changes the step size.
class FClock
{
public:
    static constexpr double StepSeconds = 15.;
    static constexpr int MaxStepsPerAdvance = 8;
    static constexpr double MaxRate = 3600.;
    // Keep integer model times and half-step times exactly representable as doubles.
    static constexpr std::int64_t MaxSteps = (std::int64_t(1) << 36);
    static constexpr double MaxSeconds = double(MaxSteps) * StepSeconds;

    std::int64_t CompletedSteps() const { return Steps; }
    double PendingSeconds() const { return Pending; }
    double Rate() const { return Speed; }
    // Interpolate the light within the current weather interval. During catch-up,
    // the displayed solar position stays within one step of the integrated state.
    double Seconds() const { return double(Steps) * StepSeconds + std::min(Pending, StepSeconds); }

    static bool IsValidState(std::int64_t Completed, double Outstanding, double Rate)
    {
        return Completed >= 0 && Completed <= MaxSteps && std::isfinite(Outstanding)
            && Outstanding >= 0. && Outstanding <= double(MaxSteps - Completed) * StepSeconds
            && std::isfinite(Rate) && Rate >= 0. && Rate <= MaxRate;
    }

    bool Restore(std::int64_t Completed, double Outstanding, double Rate)
    {
        if (!IsValidState(Completed, Outstanding, Rate)) return false;
        Steps = Completed;
        Pending = Outstanding;
        Speed = Rate;
        return true;
    }

    bool SetRate(double Rate)
    {
        if (!std::isfinite(Rate) || Rate < 0. || Rate > MaxRate) return false;
        Speed = Rate;
        return true;
    }

    // Game delta already reflects engine pause and dilation. Callers that invoke
    // Advance while paused should use SetRate(0); that freezes outstanding debt too.
    template<class StepFunction>
    int Advance(double DeltaSeconds, StepFunction&& Integrate)
    {
        if (!std::isfinite(DeltaSeconds) || DeltaSeconds < 0. || Speed == 0.) return 0;
        const double NewPending = Pending + DeltaSeconds * Speed;
        if (!IsValidState(Steps, NewPending, Speed)) return 0;
        Pending = NewPending;
        int Count = 0;
        // Absorb round-off when many small frame deltas end exactly on a boundary.
        constexpr double BoundaryEpsilon = 1.e-11;
        while (Count < MaxStepsPerAdvance && Steps < MaxSteps && Pending + BoundaryEpsilon >= StepSeconds)
        {
            Integrate(StepSeconds, (double(Steps) + .5) * StepSeconds);
            ++Steps;
            ++Count;
            Pending = std::max(0., Pending - StepSeconds);
        }
        return Count;
    }

private:
    std::int64_t Steps = 0;
    double Pending = 0.;
    double Speed = 1.;
};

// Positive spin about body +Z, measured eastward. Body-fixed stellar direction
// rotates through the negative of this angle when the inertial direction is fixed.
inline double RotationDegrees(double Seconds, double PeriodHours)
{
    const double Period = 3600. * PeriodHours;
    if (!std::isfinite(Seconds) || !(Period > 0.) || !std::isfinite(Period)) return 0.;
    double Phase = std::fmod(Seconds, Period) / Period;
    if (Phase < 0.) Phase += 1.;
    return Phase * 360.;
}

struct FSolarAngles
{
    double LocalHours = 0.;
    double ElevationDegrees = 0.;
    double AzimuthDegrees = 0.;
    bool LocalTimeDefined = false;
    bool AzimuthDefined = false;
    bool Valid = false;
};

// Body-fixed right-handed axes, +Z north. Azimuth increases clockwise from
// north toward east, in [0,360). Local apparent solar time is noon at transit.
inline FSolarAngles SolarAngles(double UpX, double UpY, double UpZ, double SunX, double SunY, double SunZ)
{
    constexpr double RadiansToDegrees = 57.295779513082320877;
    constexpr double PoleTolerance = 1.e-12;
    FSolarAngles Out;
    const double UpLength = std::hypot(std::hypot(UpX, UpY), UpZ);
    const double SunLength = std::hypot(std::hypot(SunX, SunY), SunZ);
    if (!(UpLength > 0.) || !(SunLength > 0.) || !std::isfinite(UpLength) || !std::isfinite(SunLength)) return Out;
    UpX /= UpLength; UpY /= UpLength; UpZ /= UpLength;
    SunX /= SunLength; SunY /= SunLength; SunZ /= SunLength;
    const double ElevationSine = std::clamp(UpX*SunX + UpY*SunY + UpZ*SunZ, -1., 1.);
    Out.ElevationDegrees = std::asin(ElevationSine) * RadiansToDegrees;
    Out.Valid = true;
    const double Horizontal = std::hypot(UpX, UpY);
    if (Horizontal <= PoleTolerance) return Out;
    const double East = (-UpY*SunX + UpX*SunY) / Horizontal;
    const double TowardMeridian = (UpX*SunX + UpY*SunY) / Horizontal;
    const double North = Horizontal*SunZ - UpZ*TowardMeridian;
    if (std::hypot(SunX, SunY) > PoleTolerance)
    {
        const double HourAngle = std::atan2(-East, TowardMeridian);
        Out.LocalHours = std::fmod(36. + HourAngle * (RadiansToDegrees / 15.), 24.);
        Out.LocalTimeDefined = true;
    }
    if (std::hypot(North, East) > PoleTolerance)
    {
        Out.AzimuthDegrees = std::fmod(360. + std::atan2(East, North) * RadiansToDegrees, 360.);
        Out.AzimuthDefined = true;
    }
    return Out;
}
}
