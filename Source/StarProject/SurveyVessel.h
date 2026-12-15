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
    inline constexpr double MaxEyeZ=125.; // Head clearance below the overhead liner.
    // Positive outward distances let both hatches use the same threshold
    // crossing, jump, deck movement, gravity and checkpoint rules.
    struct FCabin
    {
        FVector Seat, Aisle;
        double Side, DoorX, Sill, MaxZ, MinX, MaxX, SeatReach;
        double Width(double X) const { return Side>0. ? 53. : (X<332.?70.:86.); }
        bool AtPortal(double X) const { return FMath::Abs(X-DoorX)<(Side>0.?29.:36.); }
        bool AtSeat(FVector Eye) const { return Eye.X>=SeatReach && FMath::Abs(Eye.Y)<54.; }
        bool AtDoor(FVector Eye) const { return FMath::Abs(Eye.X-DoorX)<75. && Side*Eye.Y>(Side>0.?36.:50.); }
        bool InHatchBore(FVector Eye) const
        {
            return FMath::Abs(Eye.X-DoorX)<65. && Side*Eye.Y<=200. && Side*Eye.Y>91. &&
                Eye.Z>Aisle.Z-79. && Eye.Z<MaxZ+1.;
        }
        bool ContainsEye(FVector Eye) const
        {
            const double W=Width(Eye.X);
            return Eye.X>=MinX-.01 && Eye.X<=MaxX+.01 && Side*Eye.Y>=-W-.01 &&
                Side*Eye.Y<=(AtPortal(Eye.X)?Sill:W)+.01 && Eye.Z>=Aisle.Z-1. && Eye.Z<=MaxZ+.01;
        }
        bool NearExteriorDoor(FVector Eye) const
        {
            return FMath::Abs(Eye.X-DoorX)<130. && Side*Eye.Y>=100. && Side*Eye.Y<(Side>0.?545.:425.) &&
                Eye.Z>-100. && Eye.Z<MaxZ+15.;
        }
    };
    inline const FCabin Original{SeatEye,AisleEye,-1.,220.,-AirlockSillY,MaxEyeZ,130.,460.,410.};
    inline const FCabin Launch{{405.,0.,164.},{290.,0.,146.},1.,87.5,139.,163.,-38.,308.,251.};
    inline double AisleWidth(double X) { return Original.Width(X); }
    inline bool AtPortal(double X) { return Original.AtPortal(X); }
    inline bool InHatchBore(FVector Eye) { return Original.InHatchBore(Eye); }
    inline bool ContainsEye(FVector Eye) { return Original.ContainsEye(Eye); }
    inline bool NearExteriorDoor(FVector Eye) { return Original.NearExteriorDoor(Eye); }
    inline double Bearing(FVector Direction,FVector Up)
    {
        FVector East=FVector::CrossProduct(FVector::UpVector,Up).GetSafeNormal();
        if(East.IsNearlyZero()) East=FVector::YAxisVector;
        const FVector North=FVector::CrossProduct(Up,East);
        return FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(Direction.Dot(East),Direction.Dot(North))));
    }
    inline double Heading(FVector Forward,FVector Right,FVector Up)
    {
        return Bearing(FMath::Abs(Forward.Dot(Up))>.9999?FVector::CrossProduct(Up,Right):Forward,Up);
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
    void SetLandingGearPose(const TArray<TObjectPtr<UProceduralMeshComponent>>& Skids,
        const TArray<TObjectPtr<UProceduralMeshComponent>>& ForwardBraces,double Stow);
    void Build(AActor& Ship,TArray<TObjectPtr<UProceduralMeshComponent>>& LadderStages,
        TObjectPtr<UProceduralMeshComponent>& Door,TObjectPtr<UProceduralMeshComponent>& Armour,
        TArray<TObjectPtr<UStaticMeshComponent>>& Wings,TArray<TObjectPtr<UProceduralMeshComponent>>& Skids,
        TArray<TObjectPtr<UProceduralMeshComponent>>& ForwardBraces);
}
