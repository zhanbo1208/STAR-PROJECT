#pragma once
#include "SurveyWeather.h"

namespace WeatherValidation
{
inline long double Storage(const SurveyWeather::FColumn& C, int Body)
{
    constexpr long double SkinCapacity[] = {320000, 170000, 290000, 220000};
    // Zero latent energy is assigned to gas. Condensation releases latent heat.
    const long double N = C.CondensedN/.0280134L;
    const long double CO2 = C.CondensedCO2/.0440095L;
    return C.AirHeat + (SkinCapacity[Body]+29.12L*N+37.13L*CO2)*C.GroundK
        - 5600.L*N - 25900.L*CO2;
}
}
