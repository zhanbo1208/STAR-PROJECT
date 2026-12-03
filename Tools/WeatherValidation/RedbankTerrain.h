// Host probe for the north face of the authored Redbank ore road.
#pragma once
#include "SurveyTerrain.h"
#include "RedbankDust.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace RedbankTerrain
{
struct FFaceProfile
{
    double MinimumM=std::numeric_limits<double>::infinity();
    double MaximumM=-std::numeric_limits<double>::infinity();
    double MeanM=0., EquivalentM=0., MaxGroundErrorM=0.;
};

// ASurveyFieldDistrict::Install builds this rigid frame with MakeFromZX(up,east).
// FloorM projects a point in its tangent plane onto the triangulated terrain,
// retaining the projected local Z while preserving the caller's original east/north.
class FSiteFrame
{
public:
    static constexpr ESurveyBody Body=ESurveyBody::Ferrum;
    FSiteFrame()
    {
        Up=SurveySystem::DefaultLandingDirection(Body);
        East=FVector::CrossProduct(FVector::ZAxisVector,Up).GetSafeNormal();
        North=FVector::CrossProduct(Up,East);
        Origin=SurveySystem::WorldCm(Body,Up*SurveyTerrain::GroundRadius(Up,Body));
    }

    FVector InletPositionCm(double EastM) const
    {
        const FVector Tangent=Origin+100.*(EastM*East+SurveyWeather::FRedbankDust::NorthEdgeM*North);
        const FVector Ground=SurveyTerrain::GroundPointWorldCm(Body,Tangent);
        const double FloorCm=(Ground-Origin).Dot(Up);
        return SurveySystem::LocalCm(Body,Tangent+FloorCm*Up);
    }
private:
    FVector Origin,Up,East,North;
};

inline FFaceProfile SampleFace(int Intervals,double ParentH)
{
    constexpr double Start=76., Middle=105., HalfWidth=29.;
    FFaceProfile Profile;
    FSiteFrame Frame;
    double SumWeight=0., WeightedDeviation=0.;
    for (int I=0; I<Intervals; ++I)
    {
        const double East=Start+(I+.5)*(2.*HalfWidth/Intervals);
        const FVector Placed=Frame.InletPositionCm(East);
        const double Height=.01*Placed.Size()-SurveySystem::RadiusM(FSiteFrame::Body);
        const double TerrainCm=SurveyTerrain::GroundRadius(Placed.GetSafeNormal(),FSiteFrame::Body);
        Profile.MaxGroundErrorM=std::max(Profile.MaxGroundErrorM,.01*std::abs(Placed.Size()-TerrainCm));
        if (!std::isfinite(Height) || Height<0.) throw std::runtime_error("Inlet is below the assumed budget datum");
        const double Weight=1.-std::abs(East-Middle)/HalfWidth;
        SumWeight+=Weight;
        Profile.MinimumM=std::min(Profile.MinimumM,Height);
        Profile.MaximumM=std::max(Profile.MaximumM,Height);
        Profile.MeanM+=Weight*Height;
        WeightedDeviation+=Weight*std::expm1(-Height/ParentH);
    }
    Profile.MeanM/=SumWeight;
    // Exact scalar equivalent for this above-datum exponential H and uniform parent cell.
    Profile.EquivalentM=-ParentH*std::log1p(WeightedDeviation/SumWeight);
    return Profile;
}
}
