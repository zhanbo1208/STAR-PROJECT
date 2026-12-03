#pragma once

#include "CoreMinimal.h"
#include <algorithm>
#include <array>
#include <cmath>

// Opt-in, fixed-altitude regional presentation input. No clock, smoothing
// history, displacement accumulation, texture upload or actor ownership.
namespace SurveyRegional
{
struct FSample
{
    FVector WindBodyMS = FVector::ZeroVector;
    double HazeExcessPerM = 0., DustKgM2 = 0., AirK = 0.;
};

struct FTile
{
    static constexpr int Width = 5;
    FVector Up = FVector::XAxisVector, Across = FVector::YAxisVector, Along = FVector::ZAxisVector;
    double HalfSlope = 0., WeatherSeconds = 0.;
    std::array<FSample, Width * Width> Nodes{};

    // Gnomonic coordinates on the square tangent to the patch centre. Points
    // across a map seam or at a pole do not need special texture coordinates.
    bool Read(const FVector& BodyDirection, FSample& Out) const
    {
        const double Length = BodyDirection.Size();
        if (!(HalfSlope > 0.) || !(Length > 0.) || !std::isfinite(Length)) return false;
        const FVector Direction = BodyDirection / Length;
        const double Face = Direction.Dot(Up);
        if (!(Face > 0.)) return false;
        const double U = Direction.Dot(Across) / (Face * HalfSlope);
        const double V = Direction.Dot(Along) / (Face * HalfSlope);
        constexpr double EdgeEpsilon = 2.e-12;
        if (std::abs(U) > 1. + EdgeEpsilon || std::abs(V) > 1. + EdgeEpsilon) return false;
        const double X = .5 * (Width - 1) * (1. + std::clamp(U, -1., 1.));
        const double Y = .5 * (Width - 1) * (1. + std::clamp(V, -1., 1.));
        const int I = std::min(int(X), Width - 2), J = std::min(int(Y), Width - 2);
        FSample Result;
        for (int Row = 0; Row < 2; ++Row)
            for (int Col = 0; Col < 2; ++Col)
            {
                const double Weight = (Col ? X - I : 1. - (X - I)) * (Row ? Y - J : 1. - (Y - J));
                const auto& S = Nodes[(J + Row) * Width + I + Col];
                Result.WindBodyMS += Weight * S.WindBodyMS;
                Result.HazeExcessPerM += Weight * S.HazeExcessPerM;
                Result.DustKgM2 += Weight * S.DustKgM2;
                Result.AirK += Weight * S.AirK;
            }
        Result.WindBodyMS = FVector::VectorPlaneProject(Result.WindBodyMS, Direction);
        Out = Result;
        return true;
    }
};

// AxisHint is the intended positive tile X axis in body coordinates. Reject a
// parallel hint; at a pole the caller explicitly selects its meridian.
// Query(Direction, Node, Seconds) must return authoritative same-altitude data.
template<class TQuery>
bool BuildTile(const FVector& Centre, const FVector& AxisHint, double HalfWidthDeg, TQuery&& Query, FTile& Out)
{
    if (!(HalfWidthDeg >= .01 && HalfWidthDeg <= 30.) || Centre.ContainsNaN() || AxisHint.ContainsNaN()) return false;
    const double C = Centre.Size(), A = AxisHint.Size();
    if (!(C > 0.) || !(A > 0.) || !std::isfinite(C) || !std::isfinite(A)) return false;
    FTile Tile;
    Tile.Up = Centre / C;
    const FVector Projected = FVector::VectorPlaneProject(AxisHint / A, Tile.Up);
    const double Len = Projected.Size();
    if (!(Len > 1.e-8)) return false;
    Tile.Across = Projected / Len;
    Tile.Along = FVector::CrossProduct(Tile.Up, Tile.Across);
    Tile.HalfSlope = std::tan(HalfWidthDeg * .01745329251994329577);
    for (int J = 0; J < FTile::Width; ++J)
        for (int I = 0; I < FTile::Width; ++I)
        {
            const double U = (2. * I / (FTile::Width - 1) - 1.) * Tile.HalfSlope;
            const double V = (2. * J / (FTile::Width - 1) - 1.) * Tile.HalfSlope;
            const FVector D = (Tile.Up + Tile.Across * U + Tile.Along * V).GetSafeNormal();
            FSample& S = Tile.Nodes[J * FTile::Width + I];
            double T = 0.;
            if (!Query(D, S, T) || !std::isfinite(T) || T < 0. || S.WindBodyMS.ContainsNaN()
                || !std::isfinite(S.AirK) || S.AirK < 0. || !std::isfinite(S.HazeExcessPerM) || S.HazeExcessPerM < 0.
                || !std::isfinite(S.DustKgM2) || S.DustKgM2 < 0.) return false;
            if (I == 0 && J == 0) Tile.WeatherSeconds = T;
            else if (Tile.WeatherSeconds != T) return false;
        }
    Out = Tile;
    return true;
}
}
