#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyPort.h"
#include "../SurveyTerrain.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/HUD.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMeridianPort,"StarProject.Settlement.MeridianPort",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FMeridianPort::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport->GetWorld();
    TActorIterator<ASurveyPort> It(World);
    if(!TestTrue(TEXT("Port saved in the default map"),bool(It))) return false;
    auto* Port=*It;
    const auto Local=[Port](double X,double Y,double Z){return Port->GetActorTransform().TransformPosition(FVector(X,Y,Z)*100.);};
    auto Trace=[&](double X,double Y,double Top,double Bottom,FHitResult& H){
        return World->LineTraceSingleByChannel(H,Local(X,Y,Top),Local(X,Y,Bottom),ECC_GameTraceChannel1) && H.GetActor()==Port;
    };
    auto Ground=[&](double X,double Y){
        const FVector N=Local(X,Y,0.).GetSafeNormal();
        return (N.X*SurveyTerrain::GroundRadius(N)-SurveyTerrain::MeanRadius)/100.;
    };
    // Read the actual cooked paint instances from above. A flipped 02 resembles 05
    // even when the pad transform and the navigation pin are correct.
    const auto* Paint=FindObjectFast<UHierarchicalInstancedStaticMeshComponent>(Port,TEXT("Paint"));
    if(!TestNotNull(TEXT("Airport paint layer"),Paint))return false;
    TArray<FVector2D> Strokes;
    for(int I=0;I<Paint->GetInstanceCount();++I)
    {
        FTransform T;
        if(Paint->GetInstanceTransform(I,T))Strokes.Add(FVector2D(T.GetLocation())*.01);
    }
    const FVector2D Bars[]={{0,-10.3},{5.3,-5.16},{5.3,5.16},{0,10.3},{-5.3,5.16},{-5.3,-5.16},{0,0}};
    constexpr int Glyphs[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    for(int I=0;I<Port->HangarCount;++I){
        FVector P=Port->GetActorTransform().InverseTransformPosition(Port->PadPosition(I))/100.;
        for(int D=0;D<2;++D)
        {
            const FVector2D Centre=FVector2D(P)+FVector2D(D?-16.:-32.,-16.);
            int Observed=0;
            for(int B=0;B<UE_ARRAY_COUNT(Bars);++B)
                if(Strokes.ContainsByPredicate([&](FVector2D S){return S.Equals(Centre+Bars[B],.05);}))
                    Observed|=1<<B;
            TestEqual(*FString::Printf(TEXT("Hangar %02d painted digit %d"),I+1,D+1),
                Observed,Glyphs[D?(I+1)%10:(I+1)/10]);
        }
        FHitResult H;
        if(!TestTrue(TEXT("Open sky to hangar floor"),Trace(P.X,P.Y,P.Z+300.,P.Z-1.,H) &&
           FVector::Dist(H.ImpactPoint,Port->PadPosition(I))<2.)) return false;
    }
    // Project the actual, tilted upper surface into the survey plane. It is a
    // parallelogram, so separation must hold on a face normal of either lot.
    struct FParcel
    {
        FVector2D Centre,U,V;
        double Left,Right;
        int32 Index;
        double Radius(FVector2D Axis) const
        {
            return FMath::Abs(Axis.Dot(U))+FMath::Abs(Axis.Dot(V));
        }
        bool Contains(FVector2D P,double Margin) const
        {
            for(const FVector2D A:{U,V})
            {
                const FVector2D Axis=FVector2D(-A.Y,A.X).GetSafeNormal();
                if(FMath::Abs((P-Centre).Dot(Axis))>Radius(Axis)-Margin)return false;
            }
            return true;
        }
        bool Separate(const FParcel& B) const
        {
            for(const FVector2D A:{U,V,B.U,B.V})
            {
                const FVector2D Axis=FVector2D(-A.Y,A.X).GetSafeNormal();
                if(FMath::Abs((B.Centre-Centre).Dot(Axis))>=Radius(Axis)+B.Radius(Axis)-.001)return true;
            }
            return false;
        }
    };
    TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Layers(Port);
    TArray<FParcel> Lots;
    TArray<FVector2D> Roofs;
    TArray<TPair<FVector2D,FVector2D>> Streets;
    for(auto* Layer:Layers)
    {
        const FName Name=Layer->GetFName();
        // Only a complete base counts. Repeated upper floors, crown details
        // and maintenance equipment cannot qualify an otherwise empty lot.
        if(Name!="BlockDeck" && Name!="EstateRoad" && Name!="CityPodium" && Name!="MeridianConservatory" &&
           Name!="CoreSortingHall" && Name!="TransferHangar" && Name!="CrossDock" && Name!="PressureWorks" &&
           Name!="TransferWorks" && Name!="MaterialRecovery" && Name!="StackCourt")continue;
        for(int32 I=0;I<Layer->GetInstanceCount();++I)
        {
            FTransform T;Layer->GetInstanceTransform(I,T);
            const FVector Size=T.GetScale3D(),P=T.GetLocation()*.01;
            const FQuat R=T.GetRotation();
            if(Name==TEXT("BlockDeck"))
            {
                const FVector2D C(P+R.GetAxisZ()*(Size.Z*.5)),U(R.GetAxisX()*(Size.X*.5)),V(R.GetAxisY()*(Size.Y*.5));
                const double DX=FMath::Abs(U.X)+FMath::Abs(V.X);
                Lots.Add(FParcel{C,U,V,C.X-DX,C.X+DX,I});
            }
            else if(Name==TEXT("EstateRoad") && P.X>9000.)
            {
                const FVector2D C(P),Edge(R.GetAxisX()*(Size.X*.5));
                Streets.Emplace(C-Edge,C+Edge);
            }
            else if(Name!=TEXT("EstateRoad") && P.X>9000. && FMath::Abs(P.Y)>108.)
                Roofs.Add(FVector2D(P));
        }
    }
    if(!TestTrue(TEXT("Authored developed parcels"),!Lots.IsEmpty() && !Streets.IsEmpty()))return false;
    Lots.Sort([](const FParcel& A,const FParcel& B){return A.Left<B.Left;});
    double Area=0.,First=Lots[0].Left,MaxFrontageDistance=0.;
    for(int32 I=0;I<Lots.Num();++I)
    {
        const FParcel& A=Lots[I];
        const double Size=4.*FMath::Abs(A.U.X*A.V.Y-A.U.Y*A.V.X);
        if(Size<1. || FMath::Abs(A.Centre.Y)-A.Radius(FVector2D(0.,1.))<109.9 ||
           !Roofs.ContainsByPredicate([&](FVector2D P){return P.X>A.Left && P.X<A.Right && A.Contains(P,2.);}))
        {
            AddError(FString::Printf(TEXT("Empty, degenerate or encroaching parcel %d at %s"),A.Index,*A.Centre.ToString()));
            return false;
        }
        for(int32 J=I+1;J<Lots.Num() && Lots[J].Left<A.Right;++J)
        {
            const FParcel& B=Lots[J];
            if(!A.Separate(B))
            {
                AddError(FString::Printf(TEXT("Intersecting parcel footprints %d / %d"),A.Index,B.Index));
                return false;
            }
        }
        double Nearest=1.e9;
        for(const auto& Street:Streets)
        {
            if(FMath::Max(Street.Key.X,Street.Value.X)<A.Left-60. || FMath::Min(Street.Key.X,Street.Value.X)>A.Right+60.)continue;
            const FVector2D Span=Street.Value-Street.Key;
            for(double Sign:{-1.,1.})
            {
                const FVector2D Gate=A.Centre+Sign*A.V;
                const FVector2D Road=Street.Key+Span*FMath::Clamp((Gate-Street.Key).Dot(Span)/Span.SizeSquared(),0.,1.);
                Nearest=FMath::Min(Nearest,(Road-Gate).Size());
            }
            if(Nearest<20.)break;
        }
        if(Nearest>35.)
        {
            AddError(FString::Printf(TEXT("No street frontage within 35 m of parcel %d at %s (%.2f)"),A.Index,*A.Centre.ToString(),Nearest));
            return false;
        }
        MaxFrontageDistance=FMath::Max(MaxFrontageDistance,Nearest);
        Area+=Size/1.e6;
    }
    AddInfo(FString::Printf(TEXT("%d individually developed city parcels, %.3f km2, terminal-to-western-edge %.3f km, street access within %.2f m"),Lots.Num(),Area,(First-101.)/1000.,MaxFrontageDistance));
    TestTrue(TEXT("Developed city alone exceeds 45 square kilometres"),Area>45.);
    TestTrue(TEXT("Airport is approximately 10 km outside city"),First-101.>9000. && First-101.<11000.);
    FHitResult Crown;
    const double Civic=Ground(Port->CityStation,78.);
    TestTrue(TEXT("Headquarters crowns the civic commons"),Trace(Port->CityStation,78.,Civic+950.,Civic,Crown)
        && FVector::Dist(Crown.ImpactPoint,Local(Port->CityStation,78.,Civic+Port->HubRoof+Port->SpireHeight))<4.);
    double HighestOther=-1.e9;
    for(auto* L:Layers){
        const FBox Mesh=L->GetStaticMesh()->GetBoundingBox();
        for(int I=0;I<L->GetInstanceCount();++I){
            FTransform T;L->GetInstanceTransform(I,T);
            const FVector P=T.GetLocation()/100.;
            // Exclude the tower footprint, including its own beacon and stepped crown.
            if(FMath::Abs(P.X-Port->CityStation)<=62. && FMath::Abs(P.Y-78.)<=74.)continue;
            HighestOther=FMath::Max(HighestOther,Mesh.TransformBy(T).Max.Z*.01);
        }
    }
    TestTrue(TEXT("Landmark roof above every other city building"),Civic+Port->HubRoof>HighestOther);
    const FVector RailEnd=Port->RailPoint(Port->Spans);
    const double StationHeight=RailEnd.Z-.30-Ground(RailEnd.X,RailEnd.Y);
    TestTrue(TEXT("Civic platform is elevated above the district"),StationHeight>=80.);
    AddInfo(FString::Printf(TEXT("Surveyed crown %.1fm above grade, roof %.1fm above highest other structure, platform %.1fm above grade"),
        Port->HubRoof+Port->SpireHeight,Civic+Port->HubRoof-HighestOther,StationHeight));
    double RouteLength=0.;
    for(int I=0;I<Port->Spans;++I)
    {
        const FVector A=Port->RailPoint(I),B=Port->RailPoint(I+1);
        RouteLength+=(B-A).Size();
        for(double T:{.01,.5,.99})
        {
            const FVector P=FMath::Lerp(A,B,T);
            FHitResult Rail;
            if(!Trace(P.X,P.Y,P.Z+5.,P.Z-4.,Rail) || Rail.GetComponent()->GetFName()!=FName(TEXT("Alloy")) ||
                FVector::Dist(Rail.ImpactPoint,Local(P.X,P.Y,P.Z))>12.)
            { AddError(FString::Printf(TEXT("Missing, buried or obstructed guideway at span %d fraction %.2f, hit %s, error %.2f cm"),I,T,*GetNameSafe(Rail.GetComponent()),FVector::Dist(Rail.ImpactPoint,Local(P.X,P.Y,P.Z))));return false; }
        }
    }
    AddInfo(FString::Printf(TEXT("Verified continuous guideway %.3f km"),RouteLength/1000.));
    auto* PC=World->GetFirstPlayerController();
    auto* Pawn=CastChecked<ASurveyPawn>(PC->GetPawn());
    const FVector Original=Pawn->GetActorLocation();
    auto Key=[=](FKey K,bool Down){PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));};
    auto After=[](float Time,TFunction<void()> Action){FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action),Time));};
    FSurveyFlightFixture::AtSeat(Pawn);
    Key(EKeys::F,true);
    After(.18,[=,this]{Key(EKeys::F,false);TestTrue(TEXT("Board for port approach"),Pawn->IsFlying()); Pawn->SetActorLocation(Port->PadPosition(2)+FVector::XAxisVector*1800.);Key(EKeys::LeftControl,true);});
    After(.95,[=,this]{Key(EKeys::LeftControl,false);TestTrue(TEXT("Touch down on north pad"),FMath::IsNearlyEqual(Pawn->SurfaceClearance(),220.,2.)); Key(EKeys::F,true);});
    After(.18,[=,this]{Key(EKeys::F,false);TestFalse(TEXT("Step out onto north pad"),Pawn->IsFlying());});
    After(.12,[=]{Key(EKeys::F,true);});
    After(.18,[=]{Key(EKeys::F,false);Key(EKeys::SpaceBar,true);});
    After(.6,[=,this]{Key(EKeys::SpaceBar,false);TestTrue(TEXT("Lift off from the port"),Pawn->IsFlying() && Pawn->SurfaceClearance()>500.);Pawn->SetActorLocation(Port->PadPosition(0)+FVector::XAxisVector*220.);});
    After(.2,[=]{Key(EKeys::F,true);});
    After(.2,[=]{Key(EKeys::F,false);Pawn->TeleportDeveloper(Original);});
    // Benchmark frames can advance the entire accelerated trip during a wall-clock
    // delay. Inspect the moving car after it has covered 3 km, then wait for each stop.
    const float PreviousRate=Port->CustomTimeDilation;
    After(.2f,[=]{Port->CustomTimeDilation=40.f;Pawn->SetActorLocation(Port->StationExit(false));Key(EKeys::T,true);});
    auto Boarded=[=]{return Pawn->IsOnExpress() && Port->IsMoving();};
    auto Arrived=[=]{return !Port->IsMoving() && !Pawn->IsOnExpress();};
    FSurveyFlightFixture::When(World,Boarded,[=,this]{Key(EKeys::T,false);TestTrue(TEXT("Board express at airport"),Boarded());});
    FSurveyFlightFixture::When(World,[=]{return FVector::Dist(Port->PassengerEye(),Port->StationExit(false))>300000.;},[=,this]{
        TestTrue(TEXT("Sample taken while express is moving"),Port->IsMoving());
        TestTrue(TEXT("Passenger travels along guideway"),Pawn->IsOnExpress() && FVector::Dist(Pawn->GetActorLocation(),Port->StationExit(false))>100000.);
        TestTrue(TEXT("Passenger follows carriage"),FVector::Dist(Pawn->GetActorLocation(),Port->PassengerEye())<10.);
    });
    FSurveyFlightFixture::When(World,Arrived,[=,this]{
        TestTrue(TEXT("Disembark at Civic Commons"),!Pawn->IsOnExpress() && FVector::Dist(Pawn->GetActorLocation(),Port->StationExit(true))<80.);
        Key(EKeys::T,true);
    });
    FSurveyFlightFixture::When(World,Boarded,[=,this]{Key(EKeys::T,false);TestTrue(TEXT("Board return service"),Boarded());});
    FSurveyFlightFixture::When(World,Arrived,[=,this]{
        TestTrue(TEXT("Return safely to airport platform"),!Pawn->IsOnExpress() && FVector::Dist(Pawn->GetActorLocation(),Port->StationExit(false))<80.);
        Port->CustomTimeDilation=PreviousRate; Pawn->TeleportDeveloper(Original);
    });
    auto* Camera=World->SpawnActor<ACameraActor>();
    auto Frame=[=](FVector Eye,FVector Aim){
        Camera->SetActorLocationAndRotation(Eye,FRotationMatrix::MakeFromXZ(Aim-Eye,FVector::XAxisVector).Rotator());
        PC->SetViewTarget(Camera);PC->GetHUD()->bShowHUD=false;
    };
    AActor* Previous=PC->GetViewTarget();
    const bool HUD=PC->GetHUD()->bShowHUD;
    After(.2,[=]{Frame(Local(10400,-4400,3080),Local(15100,0,40));});
    After(.8,[]{FScreenshotRequest::RequestScreenshot(TEXT("MeridianOverview.png"),false,false);});
    After(.2,[=]{Frame(Local(14600,-800,170),Local(15000,80,155));});
    After(.8,[]{FScreenshotRequest::RequestScreenshot(TEXT("MeridianOutskirts.png"),false,false);});
    After(.2,[=]{Frame(Local(540,-610,425),Local(-230,0,0));});
    After(.8,[]{FScreenshotRequest::RequestScreenshot(TEXT("MeridianArrivals.png"),false,false);});
    After(.2,[=]{Frame(Local(1200,-290,112),Local(5200,-650,35));});
    After(.8,[]{FScreenshotRequest::RequestScreenshot(TEXT("MeridianBoulevard.png"),false,false);});
    After(.2,[=]{PC->SetViewTarget(Previous);PC->GetHUD()->bShowHUD=HUD;Camera->Destroy();});
    return true;
}
#endif
