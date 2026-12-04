#pragma once
#include "CoreMinimal.h"

enum class EFreightScale : uint8 { Hub, Small, Medium };

struct FFreightSite
{
    int Region=0, District=0, Serial=0;
    EFreightScale Scale=EFreightScale::Small;
    FString Code,Name,Commodity,Evidence;
    FVector Up=FVector::XAxisVector;
    FTransform Frame;
    double Azimuth=0.,MaxGrade=0.,PadGrade=0.,ApproachMargin=0.;
    int Variant=0;
    bool Hub() const { return Scale==EFreightScale::Hub; }
    const TCHAR* ScaleName() const;
    FVector At(double X,double Y,double Height=0.) const;
    FVector Pad(int Index=0) const;
    FVector Desk() const;
    TArray<FVector2D> Berths() const;
    FVector2D BerthHalfExtent() const;
    FVector2D HalfExtent() const;
    double FaceX() const { return Scale==EFreightScale::Medium?82.:48.; }
};

struct FFreightSettings
{
    int Seed=84127, Hubs=6, Small=120, Medium=36;
    double SeparationKm=2.8, RegionSpacingKm=950.;
    static FFreightSettings Read();
};

struct FFreightRock
{
    FVector Position;
    double Radius;
    FName Bed;
};
struct FFreightGround
{
    TArray<FFreightRock> Rocks;
    TArray<int> Exposures;
    TMultiMap<FIntVector,int> Bins;
    TArray<FVector> Protected;
    void Read(UWorld* World);
    void Nearby(FVector Position,TArray<int>& Result) const;
};
namespace FreightCatalog
{
    inline const FVector2D InterchangeOffset(62.,-396.);
    double DistanceKm(const FVector& A,const FVector& B);
    double Bearing(const FVector& A,const FVector& B);
    bool Validate(FFreightSite& Site,const FFreightGround& Ground);
    TArray<FFreightSite> Generate(const FFreightSettings& Settings,const FFreightGround& Ground);
}
