#pragma once

#include "CoreMinimal.h"

namespace QuantumSight
{
    constexpr double Width=1024., Height=384., DepthCm=84., PixelCm=.12;
    const FVector2D Centre(Width*.5,Height*.5);
    struct FMarker
    {
        int Id;
        FVector2D Anchor, Centre;
        double Radius;
        bool Available;
    };
}
