#include "SurveyWalk.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"

FVector SurveyWalk::Sweep(UWorld& World,FVector Eye,FVector Target,FVector Up,
                           ECollisionChannel Channel,const AActor* Ignore)
{
    FVector Remaining=Target-Eye;
    if(Remaining.IsNearlyZero())return Eye;
    constexpr double Skin=.65; // cm, independent of frame length and walk speed
    const FVector Offset=-66.*Up;
    const FQuat Body=FQuat::FindBetweenNormals(FVector::ZAxisVector,Up);
    const FCollisionShape Shape=FCollisionShape::MakeCapsule(32.f,75.f);
    const bool LevelStride=FMath::Abs(Remaining.Dot(Up))<.01;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SurveyWalk),false,Ignore);
    Params.bFindInitialOverlaps=true;
    FVector PreviousNormal=FVector::ZeroVector;
    double Recovery=0.;
    for(int Pass=0;Pass<6 && !Remaining.IsNearlyZero(.001);++Pass)
    {
        FHitResult Hit;
        if(!World.SweepSingleByChannel(Hit,Eye+Offset,Eye+Offset+Remaining,Body,Channel,Shape,Params))
            return Eye+Remaining;
        FVector Normal=Hit.Normal.GetSafeNormal();
        if(Normal.IsNearlyZero())Normal=Hit.ImpactNormal.GetSafeNormal();
        if(Normal.IsNearlyZero())break;
        // The lower dome touching a 44 cm skirting board reports an upward
        // normal even on a vertical wall. Keep a level stride on the deck.
        const FVector Lateral=FVector::VectorPlaneProject(Normal,Up);
        const bool SideContact=LevelStride && Lateral.SizeSquared()>.02;
        if(SideContact)Normal=Lateral.GetSafeNormal();

        if(Hit.bStartPenetrating)
        {
            // Resolve one overlap at a time. At a seam the next sweep can find
            // another face, so keep the outstanding movement for that sweep.
            const double Depth=FMath::Max(0.,double(Hit.PenetrationDepth))/(SideContact?Lateral.Size():1.);
            const double Distance=FMath::Min(33.-Recovery,Depth+Skin);
            if(Distance<=0.)break;
            Eye+=Normal*Distance;
            Recovery+=Distance;
            continue;
        }

        const double Time=FMath::Clamp(double(Hit.Time),0.,1.);
        const double Into=-Remaining.Dot(Normal);
        const double SafeTime=FMath::Max(0.,Time-Skin/FMath::Max(Skin,Into));
        Eye+=Remaining*SafeTime;
        Remaining*=1.-SafeTime;

        // Do not turn a lateral push against a sloping handrail into a climb.
        // Foot probes handle walkable slopes and the tops of steps separately.
        const double Inward=Remaining.Dot(Normal);
        if(Inward<0.)Remaining-=Normal*Inward;
        if(PreviousNormal.Dot(Remaining)<-.001)
        {
            const FVector Edge=(PreviousNormal^Normal).GetSafeNormal();
            Remaining=Edge*Remaining.Dot(Edge);
        }
        PreviousNormal=Normal;
        // At an exact contact a parallel sweep may report the same face at
        // time zero. Open a small gap only if it fits on the opposite side.
        if(SafeTime==0. && !Remaining.IsNearlyZero() &&
           !World.OverlapBlockingTestByChannel(Eye+Offset+Normal*Skin,Body,Channel,Shape,Params))
            Eye+=Normal*Skin;
    }
    return Eye;
}
