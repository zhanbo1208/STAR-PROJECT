// Measure axle centres against the physical, installed guideway, including
// the extensions beyond the two station datums. All calculations here use cm.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyPort.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFieldworkWheels,"StarProject.Art.RunningGear",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFieldworkWheels::RunTest(const FString&)
{
    UWorld* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    if(!TestNotNull(TEXT("Installed game world"),World))return false;
    TActorIterator<ASurveyPort> Places(World);
    if(!TestTrue(TEXT("Meridian Express"),bool(Places)))return false;
    ASurveyPort& Port=**Places;
    const bool WasCity=Port.CityBound();
    const double Original=Port.TripProgress();
    TArray<FTransform> Bed;
    TArray<UStaticMeshComponent*> Shafts;
    TInlineComponentArray<UStaticMeshComponent*> Fittings(&Port);
    for(auto* Part:Fittings)
    {
        UStaticMesh* Mesh=Part->GetStaticMesh();
        if(!Mesh)continue;
        if(Mesh->GetFName()==TEXT("ExpressAxle"))Shafts.Add(Part);
        if(Mesh->GetFName()!=TEXT("RailGuideway"))continue;
        if(auto* Track=Cast<UInstancedStaticMeshComponent>(Part))
        {
            for(int32 I=0;I<Track->GetInstanceCount();++I)
            {
                FTransform Placed;
                if(!Track->GetInstanceTransform(I,Placed,true))continue;
                Bed.Add(Placed.GetRelativeTransform(Port.GetActorTransform()));
            }
        }
    }
    if(!TestTrue(TEXT("Guideway including the ends"),Bed.Num()>=602))return false;
    const bool Historical=FParse::Param(FCommandLine::Get(),TEXT("CompareFixedAxles"));
    if(!Historical && !TestEqual(TEXT("Four rolling wheelsets"),Shafts.Num(),4))return false;
    if(!Historical)
    {
        Shafts.Sort([&](const UStaticMeshComponent& A,const UStaticMeshComponent& B)
        {
            const FTransform Floor=Port.CarFrame();
            return Floor.InverseTransformPosition(A.GetComponentLocation()).X<Floor.InverseTransformPosition(B.GetComponentLocation()).X;
        });
        for(auto* Part:Shafts)
        {
            TestTrue(TEXT("Wheelset is visual only"),Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            TestTrue(TEXT("Calibrated rolling radius"),FMath::IsNearlyEqual(Part->GetStaticMesh()->GetBounds().BoxExtent.Z,42.7,.05));
        }
    }
    constexpr double Axle[]={-711.,-529.,529.,711.};
    int64 N=0;
    double High=-DBL_MAX,Low=DBL_MAX,MaxSide=0.,HighTime=0.,HighAxle=0.,SignedHigh=0.;
    double Rotation=0.;
    FQuat Previous=FQuat::Identity;
    for(bool City:{true,false})
    {
        for(int32 Step=0;Step<=1440;++Step)
        {
            const double Trip=Step/1440.;
            Port.RestoreService(City,Trip);
            const FTransform Vehicle=Port.CarFrame().GetRelativeTransform(Port.GetActorTransform());
            for(int32 K=0;K<4;K++)
            {
                FTransform Wheel;
                if(Historical)
                    Wheel=FTransform(Vehicle.GetRotation(),Vehicle.TransformPosition(FVector(Axle[K],0.,43.)));
                else
                    Wheel=Shafts[K]->GetComponentTransform().GetRelativeTransform(Port.GetActorTransform());
                if(K==0 && Step>0)Rotation+=Previous.AngularDistance(Wheel.GetRotation());
                if(K==0)Previous=Wheel.GetRotation();
                for(double Sign:{-1.,1.})
                {
                    const FVector Centre=Wheel.TransformPosition(FVector(0.,Sign*133.5,0.));
                    double Nearest=DBL_MAX,Side=DBL_MAX,Height=DBL_MAX;
                    for(const FTransform& Rail:Bed)
                    {
                        if(FMath::Abs(Rail.GetLocation().X-Centre.X)>1750.)continue;
                        const FVector Within=Rail.InverseTransformPosition(Centre);
                        const double Delta=FMath::Max(0.,FMath::Abs(Within.X)-1249.2)*Rail.GetScale3D().X;
                        const double Lateral=FMath::Abs(Within.Y-Sign*133.5);
                        const double Dist=FMath::Square(Delta)+FMath::Square(Lateral);
                        if(Dist<Nearest)
                        {
                            Side=Lateral;
                            Height=Within.Z-.3-42.7;
                            Nearest=Dist;
                        }
                    }
                    if(Height>High)
                    {
                        High=Height;
                        HighTime=Trip;
                        HighAxle=Axle[K];
                        SignedHigh=(City?1.:-1.)*Sign;
                    }
                    Low=FMath::Min(Low,Height);
                    MaxSide=FMath::Max(MaxSide,Side);
                    ++N;
                }
            }
        }
    }
    Port.RestoreService(WasCity,Original);
    AddInfo(FString::Printf(TEXT("Measured %lld wheel/rail positions, %d guideways. Signed gap %.3f to %.3f mm. Side %.3f mm. High at %.5f, axle %.0f, sign %.0f, rotation %.1f rad"),
        N,Bed.Num(),Low*10.,High*10.,MaxSide*10.,HighTime,HighAxle,SignedHigh,Rotation));
    TestTrue(TEXT("Wheel centres stay on the rail head"),MaxSide<5.4);
    TestTrue(TEXT("Nominal tread within 4 mm of the head"),High<.4 && Low>-.4);
    TestTrue(TEXT("Axles turn on both journeys"),Rotation>1000.);
    return true;
}
#endif
