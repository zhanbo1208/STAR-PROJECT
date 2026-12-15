#pragma once

#include "CoreMinimal.h"
#include "SurveyAtmosphereModel.h"
#include "SurveyCoordinates.h"

class ASurveyOrbitSystem;

// Frame uses UE centimetres. All physical samples below are SI in parallel world axes.
// Velocity stored on the pawn is relative to this translating frame inside the local orbit.
struct FSurveyEnvironment
{
    ESurveyBodyId Body = ESurveyBodyId::Unknown;
    int32 OrbitIndex = INDEX_NONE;
    int32 ProfileIndex = INDEX_NONE;
    double Seconds = 0.;
    FSurveyBodyFrame Frame;
    FVector Up = FVector::ZAxisVector;
    double LatitudeRad = 0.;
    double DatumM = 0.;
    TOptional<double> TerrainClearanceM;
    double VisibleTopM = 0.;
    SurveyAtmosphere::FSample Air;
    FVector GravityMS2 = FVector::ZeroVector;
    FVector WindMS = FVector::ZeroVector;

    static FSurveyEnvironment At(const ASurveyOrbitSystem* Atlas, FVector PointCm,
                                 double SimulationSeconds, bool QueryTerrain = false);
    static double SpeedLimitMS(double PressurePa);
    double CruiseLimitMS() const { return SpeedLimitMS(Air.PressurePa); }
    bool PersonalGravity() const { return Body != ESurveyBodyId::Unknown && DatumM < VisibleTopM; }
};
