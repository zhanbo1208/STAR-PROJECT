#pragma once
#include "SurveyWeather.h"
#include <cmath>
#include <vector>

namespace WeatherValidation
{
struct Face
{
    int A, B;
    FVector Normal;
    double LengthPerArea;
};

inline std::vector<Face> GridFaces(const SurveyWeather::FGlobe& Globe, int Rings, double Radius)
{
    const int Cells = Globe.CellCount(), Sectors = 2*Rings;
    std::vector<Face> Faces;
    auto Add = [&](int A, int B, double Length)
    {
        Faces.push_back({A,B,(Globe.Normal(B)-Globe.Normal(A)).GetSafeNormal(),Length/Globe.AreaM2()});
    };
    const double Width = 2.*UE_DOUBLE_PI/Sectors;
    for (int Row=0; Row<Rings; ++Row)
    {
        const double South = -1.+2.*(1+Row*Sectors)/Cells;
        const double North = -1.+2.*(1+(Row+1)*Sectors)/Cells;
        const int First = 1+Row*Sectors;
        for (int S=0; S<Sectors; ++S)
        {
            const int I = First+S;
            Add(I,First+(S+1)%Sectors,Radius*(std::asin(North)-std::asin(South)));
            Add(I,Row+1==Rings ? Cells-1 : I+Sectors,Radius*Width*std::sqrt(1.-North*North));
            if (Row==0) Add(0,I,Radius*Width*std::sqrt(1.-South*South));
        }
    }
    return Faces;
}

}
