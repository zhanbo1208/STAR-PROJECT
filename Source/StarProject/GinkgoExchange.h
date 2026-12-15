#pragma once

#include "GinkgoStreet.h"
#include "MeridianCity.h"

// The gallery and ramp are rigid parts of Habitat A. Coordinates in metres
// relative to the west undercroft and the east Crossline platform respectively.
namespace GinkgoExchange
{
    constexpr double Half=GinkgoStreet::LinkHalf;
    constexpr double X=GinkgoStreet::LinkEnd+Half-MeridianHabitat::WindowX-MeridianCity::RailX;
    constexpr double Lip=-2.325, Top=-4.55;
    inline const FVector& Bend() {
        static const FVector Point=MeridianCity::RailFrame(0.).InverseTransformPosition(
            GinkgoStreet::LowerFrame().TransformPosition(
                FVector(GinkgoStreet::LinkEnd+Half,GinkgoStreet::CrossingY,0.)*100.))*.01;
        return Point;
    }
    inline double Bottom() {return Bend().Y+2.45;}
    inline double Floor(double Y) {
        return Bend().Z*FMath::Clamp((Top-Y)/(Top-Bottom()),0.,1.);
    }
    inline bool OnRamp(FVector P) {
        return FMath::Abs(P.X-X)<=Half+.03 && P.Y>Bend().Y-Half-.05 && P.Y<Lip+.06 &&
            P.Z>Floor(P.Y)-.05 && P.Z<Floor(P.Y)+3.32;
    }
    inline bool Gallery(FVector WheelCm,FVector& P) {
        P=GinkgoStreet::LowerFrame().InverseTransformPosition(WheelCm)*.01;
        return P.X>=GinkgoStreet::LinkStart-.10 && P.X<=GinkgoStreet::LinkEnd+.1 &&
            FMath::Abs(P.Y-GinkgoStreet::CrossingY)<=Half+.02 && P.Z>-.05 && P.Z<3.34;
    }
}
