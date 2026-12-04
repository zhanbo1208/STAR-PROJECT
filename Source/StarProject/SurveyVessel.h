#pragma once

#include "CoreMinimal.h"

class AActor;
class UProceduralMeshComponent;
class UStaticMeshComponent;

namespace SurveyVessel
{
    // Hull coordinates in centimetres. +X is the nose and +Z is the cabin ceiling.
    inline const FVector SeatEye(532., 0., 57.);
    inline const FVector AisleEye(425., 0., 79.);
    // Exterior suit and cabin movement share this plane inside the open vestibule.
    inline constexpr double AirlockSillY=-142.;
    inline bool NearExteriorDoor(FVector Eye)
    {
        return FMath::Abs(Eye.X-220.)<130. && Eye.Y<=-100.
            && Eye.Y>-425. && Eye.Z>-100. && Eye.Z<140.;
    }
    inline FTransform InstrumentMount(int Side)
    {
        const FVector Centre(628.,Side*58.,19.);
        return FTransform((SeatEye-Centre).Rotation(),Centre,FVector(.90));
    }
    inline FTransform BearingScopeMount()
    {
        return FTransform(FRotator(39,180,0),FVector(648,16,9));
    }
    inline FTransform LandingMount()
    {
        return FTransform(FRotator(26,180,0),FVector(650,-12,10));
    }
    FTransform WingPose(int Index,double Deployment);
    void Build(AActor& Ship,TArray<TObjectPtr<UProceduralMeshComponent>>& LadderStages,
        TObjectPtr<UProceduralMeshComponent>& Door,TObjectPtr<UProceduralMeshComponent>& Armour,
        TArray<TObjectPtr<UStaticMeshComponent>>& Wings,TArray<TObjectPtr<UProceduralMeshComponent>>& Skids);
}
