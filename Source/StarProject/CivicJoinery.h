#pragma once
#include "CoreMinimal.h"
class ASurveyPort;
class ASurveySettlement;

namespace CivicJoinery
{
    // Cube layers use station finishes directly. Fitted assemblies have their own
    // metre-scaled UVs and material slots.
    struct FLayer {const TCHAR* Name;const TCHAR* Asset;const TCHAR* Finish;bool Solid;};
    inline constexpr FLayer Layers[]={
        {TEXT("CivicSeatBays"),TEXT("SM_CivicSeatLight"),nullptr,true},
        {TEXT("CivicCassettes"),TEXT("SM_CivicLightCassette"),nullptr,false},
        {TEXT("CivicGalleryRibs"),TEXT("SM_CivicGalleryRib"),nullptr,true},
        {TEXT("CivicDeck"),nullptr,TEXT("MI_CivicDeck"),true},
        {TEXT("CivicPearl"),nullptr,TEXT("M_Porcelain"),true},
        {TEXT("CivicGraphite"),nullptr,TEXT("M_Graphite"),true},
        {TEXT("CivicSeatPad"),nullptr,TEXT("M_Upholstery"),true},
        {TEXT("CivicLine"),nullptr,TEXT("M_LineLight"),false},
        {TEXT("CivicIris"),nullptr,TEXT("M_Iris"),false},
        {TEXT("CivicWarm"),nullptr,TEXT("M_Courtesy"),false}
    };
    void Install(ASurveyPort& Port);
    void InstallCounter(ASurveySettlement& Exchange);
}
