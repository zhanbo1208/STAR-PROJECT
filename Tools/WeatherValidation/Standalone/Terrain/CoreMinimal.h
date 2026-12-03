// Test-only UE scalar and type adapters for the unmodified expedition terrain sources.
#pragma once
#include "../CoreMinimal.h"
#include <bit>

#define UENUM()
#define USTRUCT()
#define GENERATED_BODY()
#define UPROPERTY()
#define UE_ARRAY_COUNT(Array) std::size(Array)
constexpr double PI=UE_DOUBLE_PI;
constexpr int INDEX_NONE=-1;
using uint8=std::uint8_t;
using uint32=std::uint32_t;
using FVector3d=FVector;
struct FIntVector { int X,Y,Z; };
struct FVector2D
{
    double X,Y;
    double Size() const { return std::sqrt(X*X+Y*Y); }
};
struct FLinearColor
{
    float R,G,B,A=1.f;
    FLinearColor operator+(FLinearColor other) const { return {R+other.R,G+other.G,B+other.B,A+other.A}; }
    FLinearColor operator-(FLinearColor other) const { return {R-other.R,G-other.G,B-other.B,A-other.A}; }
    FLinearColor operator*(float s) const { return {R*s,G*s,B*s,A*s}; }
};

namespace FMath
{
inline double Sin(double x) {return std::sin(x);}
inline double Cos(double x) {return std::cos(x);}
inline double Pow(double x,double e) {return std::pow(x,e);}
inline double Atan2(double y,double x) {return std::atan2(y,x);}
inline double Exp(double x) {return std::exp(x);}
inline double Sqrt(double x) {return std::sqrt(x);}
inline int CeilToInt(double x) {return static_cast<int>(std::ceil(x));}
inline uint32 RoundUpToPowerOfTwo(uint32 x) {return std::bit_ceil(x);}
template<class T> T Min3(T a,T b,T c) {return std::min({a,b,c});}
template<class T> T Max3(T a,T b,T c) {return std::max({a,b,c});}
inline double SmoothStep(double a,double b,double x)
{
    const double t=Clamp((x-a)/(b-a),0.,1.);
    return t*t*(3.-2.*t);
}
inline FLinearColor Lerp(FLinearColor a,FLinearColor b,float alpha) {return a+(b-a)*alpha;}
}
