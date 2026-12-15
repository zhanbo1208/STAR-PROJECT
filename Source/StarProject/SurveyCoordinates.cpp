#include "SurveyCoordinates.h"

ESurveyBodyId ResolveLegacySurveyBody(FStringView PlanetId)
{
    if (PlanetId.Equals(TEXTVIEW("Survey-01"), ESearchCase::IgnoreCase))
    {
        return ESurveyBodyId::Meridian;
    }
    return ESurveyBodyId::Unknown;
}

FSurveyBodyFrame FSurveyBodyFrame::FromPose(const FTransform& Pose, FVector3d Velocity, FVector3d Omega)
{
    return {Pose.GetLocation(), Pose.GetRotation(), Velocity, Omega};
}

FSurveyBodyFrame FSurveyBodyFrame::Moving(const FTransform& Before, const FTransform& Now, double Seconds)
{
    if (Seconds <= UE_DOUBLE_SMALL_NUMBER) return FromPose(Now);
    FQuat4d Delta = (Now.GetRotation() * Before.GetRotation().Inverse()).GetNormalized();
    if (Delta.W < 0.) Delta = Delta * -1.;
    return FromPose(Now, (Now.GetLocation() - Before.GetLocation()) / Seconds, Delta.ToRotationVector() / Seconds);
}

FSurveyBodyFrame FSurveyBodyFrame::Child(const FSurveyBodyFrame& Relative) const
{
    const auto Centre = ToSystem({Relative.OriginCm, Relative.OriginVelocityCmPerSecond});
    return {Centre.PositionCm, (LocalToSystemRotation * Relative.LocalToSystemRotation).GetNormalized(),
            Centre.VelocityCmPerSecond,
            AngularVelocityRadPerSecond + LocalToSystemRotation.RotateVector(Relative.AngularVelocityRadPerSecond)};
}

FSurveyFlightState FSurveyBodyFrame::Drift(const FSurveyFlightState& Local, double Seconds) const
{
    // Constant angular velocity. Project a straight inertial trajectory into the future local axes.
    // Evaluate about the frame origin to avoid subtracting large astronomical coordinates.
    const FVector3d Omega = LocalToSystemRotation.UnrotateVector(AngularVelocityRadPerSecond);
    const FVector3d Inertial = Local.VelocityCmPerSecond + (Omega ^ Local.PositionCm);
    const FQuat4d Back = FQuat4d::MakeFromRotationVector(-Omega * Seconds);
    const FVector3d Position = Back.RotateVector(Local.PositionCm + Inertial * Seconds);
    return {Position, Back.RotateVector(Inertial) - (Omega ^ Position)};
}

FSurveyFlightState FSurveyBodyFrame::ToSystem(const FSurveyFlightState& Local) const
{
    const FVector3d Offset = LocalToSystemRotation.RotateVector(Local.PositionCm);
    const FVector3d RelativeVelocity = LocalToSystemRotation.RotateVector(Local.VelocityCmPerSecond)
        + FVector3d::CrossProduct(AngularVelocityRadPerSecond, Offset);
    return {OriginCm + Offset,
        OriginVelocityCmPerSecond + RelativeVelocity};
}

FSurveyFlightState FSurveyBodyFrame::ToLocal(const FSurveyFlightState& System) const
{
    const FVector3d Offset = System.PositionCm - OriginCm;
    const FVector3d RelativeVelocity = System.VelocityCmPerSecond - OriginVelocityCmPerSecond
        - FVector3d::CrossProduct(AngularVelocityRadPerSecond, Offset);
    return {LocalToSystemRotation.UnrotateVector(Offset),
        LocalToSystemRotation.UnrotateVector(RelativeVelocity)};
}
