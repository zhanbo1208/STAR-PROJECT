#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

namespace SurveyWalk
{
    // Eye positions in world centimetres, with up supplied by the current deck.
    FVector Sweep(UWorld& World,FVector Eye,FVector Target,FVector Up,
        ECollisionChannel Channel=ECC_GameTraceChannel1,const AActor* Ignore=nullptr);
}
