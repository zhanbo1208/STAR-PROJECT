// Cross-check the browser's longitude/latitude raster against the actual
// weather grid at cell centres and immediately to either side of every seam.
#include "SurveyWeather.h"
#include <iomanip>
#include <iostream>

int main()
{
    constexpr double Rad = UE_DOUBLE_PI / 180., EpsLonDeg = 1.e-6, EpsZ = 1.e-8;
    std::cout << std::setprecision(17);
    for (const int Rings : {6, 12, 24})
    {
        SurveyWeather::FGlobe Globe;
        Globe.Initialize(0, Rings);
        const int Count = Globe.CellCount(), Sectors = 2 * Rings;
        for (int I = 0; I < Count; ++I)
        {
            const FVector N = Globe.Normal(I);
            std::cout << "center," << Rings << ',' << I << ',' << N.X << ',' << N.Y << ',' << N.Z << '\n';
        }
        auto Test = [&](double LonDeg, double Z)
        {
            const double LatRad = std::asin(Z), Longitude = Rad * LonDeg;
            const FVector N(std::cos(LatRad) * std::cos(Longitude), std::cos(LatRad) * std::sin(Longitude), Z);
            std::cout << "point," << Rings << ',' << Globe.ContainingCell(N) << ',' << LonDeg << ',' << LatRad/Rad << '\n';
        };
        for (int RingEdge = 0; RingEdge <= Rings; ++RingEdge)
        {
            const double Z = -1. + 2. / Count + RingEdge * (2. * Sectors / Count);
            for (int Sector = 0; Sector < Sectors; ++Sector)
            {
                const double Boundary = (Sector + .5) * 360. / Sectors - 360.;
                for (double Dz : {-EpsZ, EpsZ})
                    for (double Dl : {-EpsLonDeg, EpsLonDeg})
                        Test(Boundary + Dl, Z + Dz);
            }
        }
        for (double Pole : {-1., 1.})
            for (double L : {-720., -180., 0., 180., 720.}) Test(L, Pole);
        for (double L : {-720., -540., -180., 0., 180., 540., 720.}) Test(L, .1234);
    }
}
