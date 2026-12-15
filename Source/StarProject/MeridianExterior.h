#pragma once

#include "CoreMinimal.h"

class ASurveyPort;
class UHierarchicalInstancedStaticMeshComponent;

// The surveyed plan is in port metres. One HISM per mesh is baked into the
// existing port actor. Only the finishes use per-instance data at runtime.
namespace MeridianExterior
{
struct FGroup
{
    UHierarchicalInstancedStaticMeshComponent* Component=nullptr;
    TArray<FTransform> Transforms;
    TArray<float> Data;
};
struct FKit
{
    TMap<FName,FGroup> Groups;
    FVector3f Address{1.42f,.54f,.08f}; // land use + variation, age, fringe
    void Add(FName Name,FVector P,FVector Scale=FVector::OneVector,FQuat Rotation=FQuat::Identity);
    void Box(FName Name,FVector Centre,FVector Size,double Yaw=0.);
    void Building(FVector Base,double Width,double Depth,double Height,bool Round,bool Works,const FQuat& Bearing);
    void Airfield(const ASurveyPort& Port,TFunctionRef<double(double,double)> Ground);
    void Avenue(TFunctionRef<double(double,double)> Ground);
    void Install();
};
}
