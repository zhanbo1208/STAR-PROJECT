#pragma once

#include "CoreMinimal.h"

class ASurveyPawn;
class ASurveyPort;

// All plan coordinates are metres in the current deck or surface frame.
// Keep cartography independent of the canvas so moving frames can be tested in game.
struct FSurveyFieldMap
{
    enum class EFeature { Building, Floor, Pad, Dome, Walkway, Rail, Water, Contour };
    enum class ESymbol { Lift, Stop, Service, Vessel, Rover, Mark, Number };
    struct FBlock { FVector2D Centre, Half; EFeature Kind; };
    struct FLine { FVector2D A, B; EFeature Kind; };
    struct FPin { FVector2D Point; ESymbol Kind; int Number; };

    FString Area, Place;
    double Range = 200.; // radius
    FVector2D Eye, Forward, Right, North;
    TArray<FBlock> Blocks;
    TArray<FLine> Lines;
    TArray<FPin> Pins;

    static bool Visible(const ASurveyPawn& Pilot);
    void Update(const ASurveyPawn& Pilot);
    const FString& AreaCaption() const { return Area.IsEmpty() ? Coordinates : Area; }
    double TitleRetraction(double Now);
    void ResetArrival() { LastPlace.Reset(); }
    FVector2D Local(const FVector& World) const;
    FVector2D Project(FVector2D Point) const;
    int Bearing() const;

private:
    FString Coordinates, LastArea, LastPlace;
    double ArrivalTime = 0.;
    FTransform Frame;
    FVector Position;
    TWeakObjectPtr<ASurveyPort> CachedPort;
    TWeakObjectPtr<class UHierarchicalInstancedStaticMeshComponent> CityBases;
    TArray<FVector> Pads, Street, Tracks;
    TMap<FName, TArray<FVector>> Metro;
    FVector TerrainOrigin = FVector::ZeroVector;
    TArray<FLine> Relief;
    void SetFrame(const FTransform& Transform, const FVector& World);
    void Block(FVector2D Centre, FVector2D Half, EFeature Kind = EFeature::Floor);
    void Pin(FVector2D Point, ESymbol Kind, int Number = 0);
    void Surface(const ASurveyPawn& Pilot);
    bool PortPlan(const ASurveyPawn& Pilot);
    void StationPlan(const ASurveyPawn& Pilot);
    void Contours(const FVector& World);
};
