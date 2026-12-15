#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../GinkgoStreet.h"
#include "../GinkgoExchange.h"
#include "../StationCity.h"
#include "../StationResidence.h"
#include "../SurveyOrbitalStation.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoAccess,"StarProject.Orbit.GinkgoAccess",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoAccess::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();
    TActorIterator<ASurveyOrbitalStation> It(W);
    auto* PC=W->GetFirstPlayerController();
    APawn* P=PC?PC->GetPawn():nullptr;
    if(!It || !P)return false;
    auto& S=**It;
    auto& R=*S.Residence;
    const auto Saved=R.SavedState();
    const auto Previous=P->GetActorLocation();
    const auto Wheel=S.WheelFrame();
    const auto Street=GinkgoStreet::Frame();
    R.Restore(FStationLifeState());
    int Checked=0,Doors=0;
    auto Move=[&](FVector Eye){
        const auto Here=Wheel.TransformPosition(Eye);
        P->SetActorLocation(Here);
        S.City->SetViewAnchor(Here);
        R.Advance(0.,Here);
    };
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(P);
    for(const auto& D:R.Layout().Devices) {
        const FString Id=D.Id.ToString();
        if(!Id.StartsWith(TEXT("GINKGO/")))continue;
        ++Checked;
        const FVector Up=-FVector(0,D.Approach.Y,D.Approach.Z).GetSafeNormal();
        const auto Z=Wheel.TransformVectorNoScale(Up);
        const auto Body=FQuat::FindBetweenNormals(FVector::ZAxisVector,Z);
        Move(D.Approach);
        TestFalse(Id+TEXT(" clear standing position"),W->OverlapBlockingTestByChannel(
            Wheel.TransformPosition(D.Approach)-Z*66.,Body,ECC_GameTraceChannel1,FCollisionShape::MakeCapsule(32.,75.),Params));
        auto Focused=[&](FVector Eye){return R.Focus(1,Eye,(D.Touch-Eye).GetSafeNormal())==&D;};
        TestTrue(Id+TEXT(" reachable"),Focused(D.Approach));
        if(D.Action!=StationLife::EAction::FlatDoor)continue;
        ++Doors;
        const FVector Mid=D.Touch+Street.GetUnitAxis(EAxis::Y)*58.+Up*51.;
        const FVector In=Mid+D.Facing*110.;
        auto Blocked=[&](){
            return W->SweepTestByChannel(Wheel.TransformPosition(Mid-D.Facing*110.)-Z*66.,
                Wheel.TransformPosition(In)-Z*66.,Body,ECC_GameTraceChannel1,FCollisionShape::MakeCapsule(32.,75.),Params);
        };
        FString Reply;
        TestTrue(Id+TEXT(" closed leaf blocks passage"),Blocked());
        TestTrue(Id+TEXT(" opens"),R.Use(D,D.Approach,Reply));
        R.Advance(.55,Wheel.TransformPosition(D.Approach));
        TestFalse(Id+TEXT(" open doorway is clear"),Blocked());
        TestFalse(Id+TEXT(" cannot close on resident"),R.Use(D,Mid,Reply));
        Move(In);
        TestTrue(Id+TEXT(" reachable from inside"),Focused(In));
        TestTrue(Id+TEXT(" closes from inside"),R.Use(D,In,Reply));
        R.Advance(.55,Wheel.TransformPosition(In));
        TestTrue(Id+TEXT(" closed again"),Blocked());
    }
    R.Restore(Saved);
    P->SetActorLocation(Previous);
    S.City->SetViewAnchor(Previous);
    R.Advance(0.,Previous);
    AddInfo(FString::Printf(TEXT("Examined %d interaction points and %d apartment doors on both floors"),Checked,Doors));
    return TestEqual(TEXT("All homes"),Doors,12) && TestEqual(TEXT("Five controls in each home"),Checked,60);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoConcourse,"StarProject.Orbit.GinkgoConcourse",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoConcourse::RunTest(const FString&)
{
    using namespace GinkgoStreet;
    auto* W=GEngine->GameViewport->GetWorld();
    TActorIterator<ASurveyOrbitalStation> It(W);
    APawn* P=W->GetFirstPlayerController()->GetPawn();
    if(!It || !P || !It->City || !It->Residence)return false;
    auto& S=**It;
    const auto Original=P->GetActorLocation();
    const auto Wheel=S.WheelFrame();
    const auto Local=FTransform(FVector(0.,0.,-ServiceDrop*100.))*Frame()*Wheel;
    const auto East=MeridianHabitat::DeckFrame(0.,MeridianCity::RailAzimuth)*Wheel;
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(P);
    auto At=[&](FVector Eye){
        P->SetActorLocation(Eye);
        S.City->SetViewAnchor(Eye);
        S.Residence->Advance(0.,Eye);
    };
    auto Clear=[&](const TCHAR* Label,const FTransform& T,FVector Centre,FVector Size){
        TestFalse(Label,W->OverlapBlockingTestByChannel(T.TransformPosition(Centre*100.),T.GetRotation(),
            ECC_GameTraceChannel1,FCollisionShape::MakeBox(Size*50.),Query));
    };
    auto Landing=[&](const FTransform& T,double X,double Y,double Width,double Length,double Height){
        At(T.TransformPosition(FVector(X,Y,1.75)*100.));
        Clear(TEXT("No blocker in reserved volume"),T,{X,Y,(Height+.07)/2.},{Width,Length,Height-.07});
        int Hits=0;
        for(int I=-4;I<=4;++I)for(int J=-5;J<=5;++J){
            const auto Point=T.TransformPosition(FVector(X+Width*I/8.,Y+Length*J/10.,0.)*100.);
            const auto Z=T.GetUnitAxis(EAxis::Z);
            FHitResult Floor;
            if(W->LineTraceSingleByChannel(Floor,Point+Z*31.,Point-Z*23.,ECC_GameTraceChannel1,Query) &&
               FMath::Abs(Z.Dot(Floor.ImpactPoint-Point))<5. && Floor.ImpactNormal.Dot(Z)>.99)++Hits;
        }
        TestEqual(TEXT("Flat supporting deck, including corners"),Hits,99);
        AddInfo(FString::Printf(TEXT("Landing %.2f x %.2f m, clear height %.2f m, %d/99 floor points"),Width,Length,Height,Hits));
    };
    Landing(East,GardenX,0.,GardenWidth,GardenLength,2.52);
    Clear(TEXT("Crossline exit to landing"),East,{105.16,0.,1.143},{4.,2.7,2.02});
    Landing(Local,CommonsX,CommonsY,ClearWidth,ClearLength,2.70);
    Clear(TEXT("Outside bypass lane"),Local,{14.67,2.,1.12},{1.68,34.1,2.04});
    Clear(TEXT("Cross aisle free of buffers and rails"),Local,{17.04,CrossingY,1.14},{11.43,3.36,2.12});
    Clear(TEXT("Stair return"),Local,{22.31,-21.93,1.13},{1.21,8.31,2.12});
    namespace Link=GinkgoExchange;
    const auto Platform=MeridianCity::RailFrame(0.)*Wheel;
    auto CheckGround=[&](const FTransform& FrameAt,FVector Floor) {
        const auto Ground=FrameAt.TransformPosition(Floor*100.);
        const auto Up=FrameAt.GetUnitAxis(EAxis::Z);
        FHitResult Hit;
        return W->LineTraceSingleByChannel(Hit,Ground+Up*40.,Ground-Up*25.,ECC_GameTraceChannel1,Query) &&
            FMath::Abs(Up.Dot(Hit.ImpactPoint-Ground))<1.4 && Up.Dot(Hit.ImpactNormal)>.92 &&
            S.GravityAt(Ground+Up*175.).Region==1 &&
            !W->OverlapBlockingTestByChannel(Ground+Up*113.,FrameAt.GetRotation(),ECC_GameTraceChannel1,
                FCollisionShape::MakeCapsule(32.f,75.f),Query);
    };
    int GalleryHits=0,RampHits=0;
    for(double Offset:{-.82,0.,.82}) {
        for(int I=0;I<=LinkBays*8;++I)
            if(CheckGround(Local,{LinkStart+I*BayLength/8.,CrossingY+Offset,0.}))++GalleryHits;
        for(int I=0;I<=36;++I) {
            const double Y=FMath::Lerp(Link::Bend().Y,0.,I/36.);
            if(CheckGround(Platform,{Link::X+Offset,Y,Link::Floor(Y)}))++RampHits;
        }
    }
    AddInfo(FString::Printf(TEXT("Interchange support, gravity and clearance: gallery %d, ramp %d"),GalleryHits,RampHits));
    TestEqual(TEXT("Gallery, including all eight bay seams"),GalleryHits,3*(LinkBays*8+1));
    TestEqual(TEXT("Ramp, elbow and glass opening"),RampHits,111);
    for(int I:{0,1}) {
        auto T=MeridianCity::RailFrame(I)*Wheel;
        const auto P0=T.TransformPosition({Link::X*100.,-299.,150.}),P1=T.TransformPosition({Link::X*100.,-140.,150.});
        TestEqual(TEXT("Only A platform has an opening through the south glass"),
            W->LineTraceTestByChannel(P0,P1,ECC_GameTraceChannel1,Query),I==1);
    }
    for(double Y:{FirstCarY,SecondCarY}){
        Clear(TEXT("Open carriage aisle"),Local,{LocalRailX,Y,1.269},{1.373,14.52,2.055});
        for(double D:{-DoorOffset,DoorOffset})
            Clear(TEXT("Boarding aperture"),Local,{16.256,Y+D,1.235},{2.903,1.686,2.012});
    }
    int Seats=0;
    for(const auto& D:S.Residence->Layout().Devices){
        if(!D.Id.ToString().StartsWith(TEXT("LOCAL/0")))continue;
        ++Seats;
        TestTrue(D.Id.ToString()+TEXT(" aisle interaction"),S.Residence->Focus(1,D.Approach,
            (D.Touch-D.Approach).GetSafeNormal())==&D);
        const auto Eye=Wheel.TransformPosition(D.Seated);
        TestFalse(D.Id.ToString()+TEXT(" seat clear"),W->OverlapBlockingTestByChannel(
            Eye,Local.GetRotation(),ECC_GameTraceChannel1,FCollisionShape::MakeSphere(13.),Query));
        FHitResult Support;
        const auto Z=Local.GetUnitAxis(EAxis::Z);
        TestTrue(D.Id.ToString()+TEXT(" seat over cushion"),W->LineTraceSingleByChannel(
            Support,Eye,Eye-Z*104.,ECC_GameTraceChannel1,Query) && Support.Distance<90.);
    }
    TestEqual(TEXT("Two full car interiors"),Seats,64);
    AddInfo(FString::Printf(TEXT("Tested %d car seat positions, four doorways, two aisles and the crossing"),Seats));
    for(const TCHAR* Id:{TEXT("LOCAL/BENCH01"),TEXT("LOCAL/BENCH02")}){
        const auto* Device=S.Residence->Layout().Find(Id);
        if(!TestNotNull(Id,Device))continue;
        TestTrue(TEXT("Can target seat"),S.Residence->Focus(1,Device->Approach,
            (Device->Touch-Device->Approach).GetSafeNormal())==Device);
        const auto Return=Local.InverseTransformPosition(Wheel.TransformPosition(Device->Approach))*.01;
        Clear(TEXT("Can stand up clear of seat and planters"),Local,Return-FVector(0.,0.,.71),{.82,.82,1.83});
    }
    At(Original);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoOperations,"StarProject.Orbit.GinkgoOperations",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoOperations::RunTest(const FString&)
{
    using namespace GinkgoStreet;
    // The full seated bank on the boarding side must not hold the train.
    for(const double Y:{FirstCarY,SecondCarY})for(const double Side:{-1.,1.})
        TestTrue(TEXT("Both sides of sill protected"),FGinkgoLine::InThreshold({15.4,Y+Side*DoorOffset,1.75}) &&
            FGinkgoLine::InThreshold({16.169,Y+Side*DoorOffset,1.938}));
    FGinkgoLine Block;
    Block.Request(1);Block.Advance(.43,false);Block.Advance(.18,true);Block.Advance(.6,false);
    TestTrue(TEXT("Obstruction reverses closing doors and cancels dispatch"),Block.Open(0) && Block.Position==0. && Block.Aperture==1.);
    // Compare analytic motion at common timestamps, including uneven frames.
    for(int Start=0;Start<Stops;++Start)for(int End=0;End<Stops;++End)if(Start!=End) {
        FGinkgoLine Ride;
        Ride.Position=Ride.To=Ride.At=Start;Ride.Request(End);
        auto Single=Ride;
        const double Time=Ride.Duration();
        double Peak=0.,Error=0.,T=0.;
        int N=0;
        while(T<Time+2.*Ride.Slide) {
            const double Dt=FMath::Min(Time+2.*Ride.Slide-T,.012+FMath::Fmod(++N*.0137,.109));
            const double V=Ride.Speed;
            T+=Dt;Ride.Advance(Dt,false);
            Peak=FMath::Max(Peak,FMath::Abs(V-Ride.Speed)/Dt);
            auto Sample=Single;Sample.Advance(T,false);
            Error=FMath::Max(Error,FVector::Dist(Sample.Pose().GetLocation(),Ride.Pose().GetLocation()));
            if(Ride.Speed>0. && Ride.Aperture!=0.)return TestTrue(TEXT("Never moves with an open gate"),false);
        }
        Ride.Advance(.001,false);
        TestTrue(TEXT("Exact stop under variable frame times"),Ride.Open(End) && Ride.Position==End && Error<.0001 && Peak<3.7);
    }
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> It(W);
    if(!It || !It->City->Ready())return false;
    auto& City=*It->City;auto& Line=City.WestLine;
    const int Previous=Line.To;
    FCollisionQueryParams Query;Query.AddIgnoredActor(W->GetFirstPlayerController()->GetPawn());
    int Open=0,Shut=0,Seats=0;
    for(int Stop=0;Stop<Stops;++Stop) {
        City.RestoreLocal(Stop);
        for(int K=0;K<Stops;++K) {
            const auto T=FTransform(FVector(0.,0.,-100.*ServiceDrop))*Frame(K)*It->WheelFrame();
            for(double Car:{FirstCarY,SecondCarY})for(double Side:{-1.,1.}) {
                const double Y=Car+Side*DoorOffset;
                int Hits=0;
                for(double Offset:{-60.,0.,60.}) {
                    if(W->LineTraceTestByChannel(T.TransformPosition({1480.,Y*100.+Offset,124.}),
                        T.TransformPosition({1680.,Y*100.+Offset,124.}),ECC_GameTraceChannel1,Query))++Hits;
                }
                if(K==Stop && Hits==0)++Open;
                if(K!=Stop && Hits==3)++Shut;
            }
        }
        for(const auto& D:It->Residence->Layout().Devices)if(D.Id.ToString().StartsWith(TEXT("LOCAL/0")) &&
            !FGinkgoLine::InThreshold(Line.Pose().InverseTransformPosition(D.Seated)*.01) &&
            It->Residence->Focus(1,D.Approach,(D.Touch-D.Approach).GetSafeNormal())==&D)++Seats;
        TestTrue(TEXT("Car floor matches platform tangent at rest"),Line.Open(Stop) && City.LocalFrame().Equals(
            FTransform(FVector(0.,0.,-100.*ServiceDrop))*Frame(Stop)*It->WheelFrame(),.01));
    }
    City.RestoreLocal(Previous);
    AddInfo(FString::Printf(TEXT("20 bidirectional services, %d open doorways, %d shut, %d seat targets"),Open,Shut,Seats));
    return TestEqual(TEXT("Doors open only at the train"),Open,Stops*4) &&
        TestEqual(TEXT("All vacant platforms protected"),Shut,Stops*(Stops-1)*4) &&
        TestEqual(TEXT("Seat targeting follows the consist"),Seats,Stops*64);
}
#endif
