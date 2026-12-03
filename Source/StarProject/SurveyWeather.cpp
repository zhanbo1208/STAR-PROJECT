#include "SurveyWeather.h"
#include "../../Playtests/MissionGuidance/Source/StarProject/SurveyWeatherKernel.inl"

double SurveyWeather::BaselineOpticalDepth(int32 Body)
{
    return SurveyAtmosphere::GetPlanet(Body).DustOpticalDepth;
}
