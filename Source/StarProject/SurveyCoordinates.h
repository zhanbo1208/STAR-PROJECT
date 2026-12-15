#pragma once

#include "Containers/StringView.h"
#include "Math/Quat.h"
#include "Math/Transform.h"
#include "Math/Vector.h"

// Permanent IDs, independent of atmosphere catalog order. Never renumber or reuse.
enum class ESurveyBodyId : uint8
{
    Unknown = 0,
    Meridian = 1,
    Ferrum = 2,
    Rime = 3,
    Cinder = 4,
    Star = 5
};

// Uses the same case-insensitive comparison as the legacy journal.
ESurveyBodyId ResolveLegacySurveyBody(FStringView PlanetId);

struct FSurveyFlightState
{
    FVector3d PositionCm = FVector3d::ZeroVector;
    FVector3d VelocityCmPerSecond = FVector3d::ZeroVector;
};

// A body-centred rigid frame at the same instant as the state being converted.
// Origin, origin velocity and angular velocity are in system axes. The unit
// quaternion rotates local axes into system axes. Local velocity is measured
// relative to the rotating body, so a point fixed on the body has zero local velocity.
struct FSurveyBodyFrame
{
    FVector3d OriginCm = FVector3d::ZeroVector;
    FQuat4d LocalToSystemRotation = FQuat4d::Identity;
    FVector3d OriginVelocityCmPerSecond = FVector3d::ZeroVector;
    FVector3d AngularVelocityRadPerSecond = FVector3d::ZeroVector;

    static FSurveyBodyFrame FromPose(const FTransform& Pose, FVector3d Velocity = {}, FVector3d Omega = {});
    static FSurveyBodyFrame Moving(const FTransform& Before, const FTransform& Now, double Seconds);
    FSurveyBodyFrame Child(const FSurveyBodyFrame& Relative) const;
    FSurveyFlightState Drift(const FSurveyFlightState& Local, double Seconds) const;
    FSurveyFlightState ToSystem(const FSurveyFlightState& Local) const;
    FSurveyFlightState ToLocal(const FSurveyFlightState& System) const;
};
