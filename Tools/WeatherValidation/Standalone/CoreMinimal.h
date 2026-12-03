// Test-only adapter for compiling the unmodified weather source outside Unreal.
#pragma once
#include "CoreTypes.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <numbers>
#include <memory>
#include <span>
#include <vector>

constexpr double UE_DOUBLE_PI = std::numbers::pi_v<double>;
#define check(x) assert(x)

namespace FMath
{
template<class T> T Min(T a, T b) { return std::min(a, b); }
template<class T> T Max(T a, T b) { return std::max(a, b); }
template<class T> T Clamp(T x, T low, T high) { return std::clamp(x, low, high); }
template<class T> T Square(T x) { return x*x; }
inline double Abs(double x) { return std::abs(x); }
inline double Lerp(double a, double b, double alpha) { return a+alpha*(b-a); }
inline int FloorToInt(double x) { return static_cast<int>(std::floor(x)); }
inline bool IsFinite(double x) { return std::isfinite(x); }
}

namespace FMemory
{
template<class T, std::size_t N> void Memzero(T (&a)[N]) { std::memset(a,0,sizeof(a)); }
inline void Memcpy(void* dst, const void* src, std::size_t size) { std::memcpy(dst,src,size); }
}

struct FVector
{
    double X = 0., Y = 0., Z = 0.;
    static const FVector XAxisVector, YAxisVector, ZAxisVector, ZeroVector;
    FVector operator+(FVector b) const { return {X+b.X, Y+b.Y, Z+b.Z}; }
    FVector operator-(FVector b) const { return {X-b.X, Y-b.Y, Z-b.Z}; }
    FVector operator-() const { return {-X, -Y, -Z}; }
    FVector operator*(double s) const { return {X*s, Y*s, Z*s}; }
    FVector operator/(double s) const { return *this*(1./s); }
    friend FVector operator*(double s, FVector v) { return v*s; }
    FVector& operator+=(FVector b) { return *this = *this+b; }
    double Dot(FVector b) const { return X*b.X+Y*b.Y+Z*b.Z; }
    double SizeSquared() const { return Dot(*this); }
    double Size() const { return std::sqrt(SizeSquared()); }
    static double DotProduct(FVector a, FVector b) { return a.Dot(b); }
    static double DistSquared(FVector a, FVector b) { return (a-b).SizeSquared(); }
    static double Distance(FVector a, FVector b) { return (a-b).Size(); }
    static double Dist(FVector a, FVector b) { return Distance(a,b); }
    bool IsNearlyZero(double tolerance=1.e-4) const
    {
        return std::abs(X)<=tolerance && std::abs(Y)<=tolerance && std::abs(Z)<=tolerance;
    }
    bool IsUnit(double tolerance) const { return std::abs(SizeSquared()-1.)<tolerance; }
    bool ContainsNaN() const { return !std::isfinite(X) || !std::isfinite(Y) || !std::isfinite(Z); }
    void Normalize() { *this=GetSafeNormal(); }
    void FindBestAxisVectors(FVector& a,FVector& b) const
    {
        a=std::abs(Z)>std::abs(X) && std::abs(Z)>std::abs(Y) ? XAxisVector : ZAxisVector;
        a=VectorPlaneProject(a,*this).GetSafeNormal();
        b=CrossProduct(a,*this);
    }
    FVector GetSafeNormal() const
    {
        const double squared = SizeSquared();
        return squared >= 1.e-8 ? *this*(1./std::sqrt(squared)) : ZeroVector;
    }
    FVector GetClampedToMaxSize(double limit) const
    {
        const double squared = SizeSquared();
        return squared > limit*limit ? *this*(limit/std::sqrt(squared)) : *this;
    }
    static FVector VectorPlaneProject(FVector v, FVector unit) { return v-unit*v.Dot(unit); }
    static FVector CrossProduct(FVector a, FVector b)
    {
        return {a.Y*b.Z-a.Z*b.Y, a.Z*b.X-a.X*b.Z, a.X*b.Y-a.Y*b.X};
    }
    FVector RotateAngleAxis(double degrees, FVector unit) const
    {
        const double a = degrees*UE_DOUBLE_PI/180.;
        return *this*std::cos(a)+CrossProduct(unit,*this)*std::sin(a)+unit*(Dot(unit)*(1.-std::cos(a)));
    }
};
inline const FVector FVector::XAxisVector{1.,0.,0.};
inline const FVector FVector::YAxisVector{0.,1.,0.};
inline const FVector FVector::ZAxisVector{0.,0.,1.};
inline const FVector FVector::ZeroVector{};

// Count the bytes requested by the numerical kernel's arrays. This excludes the
// allocator's own overhead and deliberately makes no claim about Unreal's heap.
inline std::size_t WeatherArrayBytes=0;
template<class T>
struct CountingAllocator
{
    using value_type=T;
    CountingAllocator() = default;
    template<class U> CountingAllocator(const CountingAllocator<U>&) {}
    T* allocate(std::size_t n)
    {
        auto* result=std::allocator<T>{}.allocate(n);
        WeatherArrayBytes+=n*sizeof(T);
        return result;
    }
    void deallocate(T* p,std::size_t n)
    {
        WeatherArrayBytes-=n*sizeof(T);
        std::allocator<T>{}.deallocate(p,n);
    }
};
template<class T,class U>
bool operator==(const CountingAllocator<T>&,const CountingAllocator<U>&) { return true; }
template<class T>
struct TArray : std::vector<T,CountingAllocator<T>>
{
    using std::vector<T,CountingAllocator<T>>::vector;
    void Add(T value) { this->push_back(value); }
    void Init(T value, int count) { this->assign(count, value); }
    void SetNum(int count) { this->resize(count); }
    void Reset() { this->clear(); }
    void Reset(int count) { this->clear(); this->reserve(count); }
    T* GetData() { return this->data(); }
    const T* GetData() const { return this->data(); }
    void Reserve(int count) { this->reserve(count); }
    template<class... Args> void Emplace(Args... args) { this->emplace_back(args...); }
    template<class Compare> void Sort(Compare cmp) { std::sort(this->begin(),this->end(),cmp); }
    void Append(const T* src, int count) { this->insert(this->end(),src,src+count); }
    void Append(std::initializer_list<T> values) { this->insert(this->end(), values); }
    T& Last() { return this->back(); }
    bool IsEmpty() const { return this->empty(); }
    int Num() const { return static_cast<int>(this->size()); }
};
template<class T> void Swap(T& a, T& b) { std::swap(a, b); }
template<class T>
struct TConstArrayView : std::span<const T>
{
    using std::span<const T>::span;
    int Num() const { return static_cast<int>(this->size()); }
    const T* GetData() const { return this->data(); }
};
