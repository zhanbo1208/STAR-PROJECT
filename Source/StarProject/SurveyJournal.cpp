#include "SurveyJournal.h"
#include "SurveyMode.h"
#include "SurveyTerrain.h"
#include "Kismet/GameplayStatics.h"
FVector FSurveyFix::Resolve() const
{
    const FVector N=Direction.GetSafeNormal();
    return N*(SurveyTerrain::GroundRadius(N)+Height);
}
FSurveyFix FSurveyFix::At(const FVector& P)
{
    FSurveyFix F;
    F.Direction=P.GetSafeNormal();
    F.Height=P.Size()-SurveyTerrain::GroundRadius(F.Direction);
    return F;
}
bool FSurveyFix::Valid() const
{
    return !Direction.ContainsNaN() && Direction.IsUnit(.001) && FMath::IsFinite(Height) && Height>=-10000. && Height<1.e14;
}
FString USurveyJournal::EnvironmentSlot(const FString& Profile, int32 Index)
{
    // Mission Guidance also uses the historical root slot names. Its snapshots
    // have a separate schema. Read legacy slots for migration, write our own pair.
    return Profile + TEXT("_EnvironmentV3_") + FString::FromInt(Index);
}
USurveyJournal* USurveyJournal::ReadCheckpoint(const FString& Profile, bool Previous, int64& LatestGeneration)
{
    USurveyJournal* Best=nullptr;
    USurveyJournal* Older=nullptr;
    // Scoped saves are authoritative. Read legacy slots only for first migration,
    // recovery, or rollback past the first v3 save. A newer standalone-edition
    // save must never supersede an existing environment checkpoint.
    for (const bool Legacy : {false, true})
    {
        if (Legacy && Best && (!Previous || Older)) break;
        const int64 LegacyCutoff = Legacy && Best ? Best->Generation : TNumericLimits<int64>::Max();
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const FString Slot = Legacy ? Profile + FString::FromInt(Index) : USurveyJournal::EnvironmentSlot(Profile, Index);
            if (!UGameplayStatics::DoesSaveGameExist(Slot, 0)) continue;
            auto* S = Cast<USurveyJournal>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
            if (!S || Legacy != (S->Version < USurveyJournal::EnvironmentVersion) || !S->Valid()) continue;
            if (Legacy && S->Generation >= LegacyCutoff) continue;
            if (!Best || S->Generation > Best->Generation) { Older = Best; Best = S; }
            else if (S->Generation < Best->Generation && (!Older || S->Generation > Older->Generation)) Older = S;
        }
    }
    LatestGeneration = Best ? Best->Generation : 0;
    return Previous ? Older : Best;
}
bool USurveyJournal::Valid() const
{
    if((Version<1 || Version>EnvironmentVersion) || Planet!=TEXT("Survey-01") || Generation<=0 || !Pilot.Valid() || !Vessel.Valid() ||
        Forward.ContainsNaN() || ShipForward.ContainsNaN() || (!FMath::IsFinite(MouseBank) || VesselTilt.ContainsNaN()) || !FMath::IsFinite(Pitch) ||
        (Version>=2 && Destination>ASurveyPawn::StationBeacon && Destination<20) || Destination<0 || Destination>=20+Marks.Num()) return false;
    if(Version==EnvironmentVersion && !Environment.Valid()) return false;
    if(InCabin && (Flying || CabinEye.ContainsNaN() || !FMath::IsFinite(CabinYaw) ||
        CabinEye.X<129. || CabinEye.X>461. || FMath::Abs(CabinEye.Y)>112. || FMath::Abs(CabinEye.Z-79.)>1.)) return false;
    for(const auto& M:Marks) if(!M.Fix.Valid() || M.Name.IsEmpty() || M.Name.Len()>64) return false;
    return true;
}
