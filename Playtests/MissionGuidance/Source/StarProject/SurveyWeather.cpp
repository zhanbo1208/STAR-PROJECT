#include "SurveyWeather.h"
#include "SurveyWeatherKernel.inl"

double SurveyWeather::BaselineOpticalDepth(int32 Body)
{
    static constexpr double Depth[] = {.075, .075, .012, .006};
    return Depth[FMath::Clamp(Body,0,GlobeCount-1)];
}
