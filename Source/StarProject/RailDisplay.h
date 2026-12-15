#pragma once

#include "CoreMinimal.h"
#include "MeridianCity.h"

class UStationCity;

// Stop numbers on a screen are always zero-based internally, including Crossline A/B.
// Read the simulation on paint, so a reopened door or restored journey replaces the old route.
struct FRailDisplay
{
    MeridianCity::ERailPhase Phase;
    int Origin, Target, Count, Seconds, Kmh;
    double Position;

    static FRailDisplay Read(const UStationCity& City, bool West);
    FString Stop(int Index) const;
    FString Code(int Index) const;
    FString Status() const;
};
