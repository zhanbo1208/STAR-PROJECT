#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "../SurveyOrbitSystem.h"
#include "../MeridianCommsArray.h"
#include "../SurveyVessel.h"
#include "../SurveyWorld.h"
#include "Camera/CameraActor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/HUD.h"
#include "Misc/FileHelper.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAtlasSystemFlightTest,"StarProject.Orbit.AtlasSystemFlight",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FAtlasSystemFlightTest::RunTest(const FString&)
{
    UWorld* W=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=W?W->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!P||!P->OrbitSystem){AddError(TEXT("No running atlas system and pilot"));return false;}
    auto* S=P->OrbitSystem.Get();
    TActorIterator<ASurveyStar> Stars(W);if(!Stars){AddError(TEXT("No stellar light"));return false;}
    auto* Star=*Stars;
    FString Text;TSharedPtr<FJsonObject> Data;
    if(!FFileHelper::LoadFileToString(Text,*(FPaths::ProjectDir()/TEXT("StarChart/orbit editor/farstar-atlas.json")))||
       !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Data))return false;
    const auto& Rows=Data->GetArrayField(TEXT("bodies"));
    auto Epoch=[](const FJsonObject& O){
        double Node=0.,I=0.;O.TryGetNumberField(TEXT("ascendingNode"),Node);O.TryGetNumberField(TEXT("inclination"),I);
        Node=FMath::DegreesToRadians(Node);I=FMath::DegreesToRadians(I);
        const double V=FMath::DegreesToRadians(O.GetNumberField(TEXT("phase"))),A=V+FMath::DegreesToRadians(O.GetNumberField(TEXT("peri")));
        const double E=O.GetNumberField(TEXT("e")),R=O.GetNumberField(TEXT("a"))*(1.-E*E)/(1.+E*FMath::Cos(V));
        const FVector X(FMath::Cos(Node),FMath::Sin(Node),0.),Y(-FMath::Sin(Node)*FMath::Cos(I),FMath::Cos(Node)*FMath::Cos(I),FMath::Sin(I));
        return (X*FMath::Cos(A)+Y*FMath::Sin(A))*R*1.e5;
    };
    const auto* Meridian=Rows.FindByPredicate([](const auto& V){return V->AsObject()->GetStringField(TEXT("id"))==TEXT("meridian");});
    if(!Meridian)return false;
    const FVector Home=Epoch(*(*Meridian)->AsObject());
    const FQuat Registration=FQuat::FindBetweenNormals(-Home.GetSafeNormal(),ASurveyStar::InitialPosition().GetSafeNormal());
    const auto& Bodies=S->Orbits();
    S->SetSeconds(0.);
    for(const auto& Pair:P->ArrayActors)Pair.Value->SetOrbitSeconds(0.);
    TArray<int> Worlds,Locals,Arrays;int Marks=0,Moons=0;UStaticMesh* Shared=nullptr;
    for(const auto& V:Rows){
        const auto O=V->AsObject();const FString Id=O->GetStringField(TEXT("id")),Name=O->GetStringField(TEXT("name"));
        const int I=S->Find(Id);
        if(O->GetStringField(TEXT("kind"))==TEXT("moon")){
            TestEqual(TEXT("Natural satellite has no deployed model: ")+Name,I,INDEX_NONE);++Moons;continue;
        }
        if(I==INDEX_NONE)continue;
        const auto* Beacon=P->QuantumBeacons.FindByPredicate([I](const auto& B){return B.Orbit==I;});
        if(!TestNotNull(Name+TEXT(" has a quantum target"),Beacon))continue;
        const FVector Actual=P->BeaconPosition(Beacon->Id);
        if(Bodies[I].Kind==EAtlasBody::Planet){
            Worlds.Add(I);
            TestTrue(Name+TEXT(" chart position"),S->Position(I,0.).Equals(Registration.RotateVector(Epoch(*O)-Home),1.));
            if(I!=S->Meridian()){
                const auto* Mesh=S->Globe(I);
                if(TestNotNull(Name+TEXT(" physical globe"),Mesh)){
                    TestTrue(Name+TEXT(" geologic material and sphere"),Mesh->GetMaterial(0)&&Mesh->Bounds.SphereRadius>0.&&
                        FMath::IsNearlyEqual(Mesh->Bounds.BoxExtent.Z,O->GetNumberField(TEXT("radius"))*1.e5,64.));
                    TestTrue(Name+TEXT(" placed at orbit center"),Mesh->GetComponentLocation().Equals(S->Position(I,0.),1.));
                }
            }
            TestTrue(Name+TEXT(" primary altitude"),FMath::Abs(S->HeightCm(Actual,I)*1.e-5-300.)<.05);
            TestTrue(Name+TEXT(" distance-scaled illumination"),FMath::IsNearlyEqual(S->LightAt(S->Position(I,0.)),
                13.5*FMath::Square(2870000.e5/Epoch(*O).Size()),1.e-5));
        }else{
            Locals.Add(Beacon->Id);TestTrue(Name+TEXT(" epoch position"),Actual.Equals(Epoch(*O),.1));
            if(Bodies[I].Kind==EAtlasBody::OrbitMark){
                ++Marks;TestTrue(Name+TEXT(" fixed reference"),S->Position(I,0.).Equals(S->Position(I,600.),.01));
                TArray<FOverlapResult> Hits;FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::AllObjects);
                W->OverlapMultiByObjectType(Hits,Actual,FQuat::Identity,Objects,FCollisionShape::MakeSphere(10000.));
                TestTrue(Name+TEXT(" empty 100 m navigation fix"),!P->ArrayActors.Contains(I)&&S->Globe(I)==nullptr&&Hits.IsEmpty());
            }else{
                auto* Actor=P->ArrayActors.FindRef(I).Get();
                if(TestNotNull(Name+TEXT(" physical array"),Actor)){
                    UStaticMesh* Mesh=CastChecked<UStaticMeshComponent>(Actor->GetRootComponent())->GetStaticMesh();
                    if(!Shared)Shared=Mesh;
                    TestTrue(Name+TEXT(" shared L-44 model"),Mesh&&Mesh==Shared);
                    Actor->SetOrbitSeconds(77.);TestTrue(Name+TEXT(" beacon follows moving model"),!Actual.Equals(Actor->GetActorLocation(),1.e5)&&P->BeaconPosition(Beacon->Id).Equals(Actor->GetActorLocation(),.01));
                    Actor->SetOrbitSeconds(0.);Arrays.Add(Beacon->Id);
                }
            }
        }
    }
    TestTrue(TEXT("Authored deployment: four worlds, six OMs, three arrays, six deferred moons"),
        Worlds.Num()==4&&Marks==6&&Arrays.Num()==3&&Moons==6);
    int ActualArrays=0;for(TActorIterator<AMeridianCommsArray> It(W);It;++It)++ActualArrays;
    TestEqual(TEXT("No duplicate array actors"),ActualArrays,Arrays.Num());
    const double Border=S->LocalLimitCm(S->Meridian());
    TestTrue(TEXT("Outermost OM plus 5% proximity"),FMath::IsNearlyEqual(Border,3150.e5,1.));
    const FVector Old=P->ShipPosition(),OldPawn=P->GetActorLocation();const auto OldHull=P->Ship->GetActorQuat();
    const int OldDestination=P->Destination;const bool Flying=P->bFlying;
    P->bFlying=true;P->UpdateViewMount();
    auto Position=[&](FVector At,FVector Target){
        const FQuat Aim=FRotationMatrix::MakeFromX(Target-At).ToQuat();
        P->Ship->SetActorLocationAndRotation(At,Aim);P->SetActorLocationAndRotation(At,Aim);
    };
    for(double Range:{1800.e5,3000.e5,Border-100.,Border+100.,20000.e5}){
        const FVector At=FVector::XAxisVector*Range;
        Position(At,P->BeaconPosition(P->CityBeacon));
        const bool Inside=Range<=Border;TArray<int> Directory;P->NavigationSignals(Directory);
        for(const auto& B:P->QuantumBeacons){
            const bool Main=B.Source.StartsWith(TEXT("Planet/"));
            TestTrue(TEXT("Visibility at shell: ")+B.Label,P->BeaconVisible(B.Id)==(Main||Inside));
        }
        TestTrue(TEXT("Navigation book uses same boundary"),Directory.Contains(P->CommsBeacon)==Inside);
        TArray<QuantumSight::FMarker> Glass;P->QuantumMarkers(Glass);
        TestTrue(TEXT("Cockpit suppresses distant local signals"),Inside||!Glass.ContainsByPredicate([&](const auto& M){return !P->FindQuantumBeacon(M.Id)->Source.StartsWith(TEXT("Planet/"));}));
        if(!Inside){P->Destination=P->CommsBeacon;TestTrue(TEXT("No hidden destination or sight lock"),!P->MeridianSignals()&&P->PlottedBeacon()!=P->CommsBeacon&&P->PickQuantumBeacon(0)!=P->CityBeacon);}
    }
    auto Advance=[&](double Dt){
        S->Tick(Dt);for(const auto& Pair:P->ArrayActors)Pair.Value->Tick(Dt);
    };
    FString Ledger=TEXT("from,to,drive_seconds,elapsed_seconds,arrival_agl_km,error_m\n");
    for(int From:Worlds)for(int To:Worlds){
        const int Goal=P->BeaconIdsBySource.FindChecked(TEXT("Planet/")+Bodies[To].Id);
        const bool Same=From==To;
        const FVector Start=Same?S->Position(From,S->Seconds())-S->North()*(Bodies[From].RadiusKm+45.)*1.e5:S->PrimaryFix(From,S->Seconds());
        Position(Start,P->BeaconPosition(Goal));P->StopQuantum();P->Destination=Goal;P->LastArrival=INDEX_NONE;
        P->TickQuantum(false,false,0,.1f);double Time=0.;
        for(int J=0;J<90&&P->DrivePhase!=EQuantumPhase::Ready;++J){
            Advance(.125);Position(P->ShipPosition(),P->BeaconPosition(Goal));P->TickQuantum(J<9,false,0,.125f);Time+=.125;
        }
        for(int J=0;J<9&&P->DrivePhase==EQuantumPhase::Ready;++J){Advance(.125);P->TickQuantum(false,true,0,.125f);Time+=.125;}
        const bool Launched=P->QuantumHasControl()&&P->DriveTarget==Goal;
        const double Flight=P->DriveRoute.Duration;double MinHeight=DBL_MAX;
        while(P->QuantumHasControl()&&Time<310.){
            Advance(.5);P->TickQuantum(false,false,0,.5f);Time+=.5;MinHeight=FMath::Min(MinHeight,P->GroundClearanceAt(P->ShipPosition()));
        }
        const double Height=S->HeightCm(P->ShipPosition(),To)*1.e-5,Miss=FVector::Distance(P->ShipPosition(),P->BeaconPosition(Goal))*.01;
        const FString Tag=Bodies[From].Name+TEXT(" -> ")+Bodies[To].Name;
        TestTrue(Tag+TEXT(" completed actual quantum drive"),Launched&&P->LastArrival==Goal&&P->DrivePhase==EQuantumPhase::Idle);
        if(Same)TestTrue(Tag+TEXT(" local primary approach uses local flight time"),Flight>=10.&&Flight<=15.);
        else TestTrue(Tag+TEXT(" 3 to 5 minutes including acquisition and alignment"),Time>=180.&&Time<=300.);
        TestTrue(Tag+TEXT(" space arrival and intercept"),FMath::Abs(Height-300.)<.1&&Miss<5.&&MinHeight>0.);
        int Pad=0;double Lateral=0.;
        TestFalse(Tag+TEXT(" primary arrival is free of hangar guidance"),P->PadGuidance(Pad,Lateral));
        if(!Same)Ledger+=FString::Printf(TEXT("%s,%s,%.3f,%.3f,%.6f,%.6f\n"),*Bodies[From].Name,*Bodies[To].Name,Flight,Time,Height,Miss);
        AddInfo(FString::Printf(TEXT("%s: %.2f s, %.4f km AGL, miss %.3f m"),*Tag,Time,Height,Miss));
        const auto Rel=P->ShipPosition()-S->Position(To,S->Seconds());
        Advance(1.);TestTrue(Tag+TEXT(" local frame holds after release"),(P->ShipPosition()-S->Position(To,S->Seconds())).Equals(Rel,.2));
    }
    FString Dir;FParse::Value(FCommandLine::Get(),TEXT("AtlasEvidence="),Dir);
    if(!Dir.IsEmpty())FFileHelper::SaveStringToFile(Ledger,*(Dir/TEXT("planet-routes.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    P->StopQuantum();P->bFlying=Flying;P->Ship->SetActorLocationAndRotation(Old,OldHull);P->SetActorLocation(OldPawn);P->Destination=OldDestination;P->UpdateViewMount();
    if(!Dir.IsEmpty()){
        auto* Camera=W->SpawnActor<ACameraActor>();auto* Previous=PC->GetViewTarget();auto* HUD=PC->GetHUD();const bool Show=HUD->bShowHUD;
        HUD->bShowHUD=false;PC->SetViewTarget(Camera);
        auto After=[](float Delay,TFunction<void()> F){FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(F),Delay));};
        for(int I:Worlds){
            After(.12,[=]{const auto C=S->Position(I,S->Seconds()),Sun=(S->StarPosition(S->Seconds())-C).GetSafeNormal();
                const auto Eye=C+(Sun+S->North()*.7).GetSafeNormal()*S->Orbits()[I].RadiusKm*2.9e5;
                Camera->SetActorLocationAndRotation(Eye,(C-Eye).Rotation());});
            After(.9,[=,this]{
                TestTrue(S->Orbits()[I].Name+TEXT(" directional light at camera"),FMath::IsNearlyEqual(double(Star->Sunlight->Intensity),S->LightAt(Camera->GetActorLocation()),.01));
                FScreenshotRequest::RequestScreenshot(Dir/(S->Orbits()[I].Name+TEXT(".png")),false,false);
            });
        }
        After(.4,[=]{PC->SetViewTarget(Previous);HUD->bShowHUD=Show;Camera->Destroy();});
        if(FParse::Param(FCommandLine::Get(),TEXT("AtlasRealtime"))){
            const int From=S->Meridian(),To=S->Find(TEXT("rime"));
            const int Goal=P->BeaconIdsBySource.FindChecked(TEXT("Planet/rime"));
            struct FLive {double Wall=0.,Game=0.;int Stage=0;bool Launched=false;FVector ArrivalOffset=FVector::ZeroVector;};
            auto Live=MakeShared<FLive>();
            auto Key=[PC](FKey K,bool Down){PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));};
            After(.1,[=]{
                const FVector At=S->PrimaryFix(From,S->Seconds());
                const FQuat Q=FRotationMatrix::MakeFromX(P->BeaconPosition(Goal)-At).ToQuat();
                P->StopQuantum();P->bFlying=true;P->LastArrival=INDEX_NONE;P->Destination=Goal;
                P->Ship->SetActorLocationAndRotation(At,Q);P->SetActorLocationAndRotation(At,Q);P->UpdateViewMount();
                PC->SetViewTarget(P);Live->Wall=FPlatformTime::Seconds();Live->Game=W->GetTimeSeconds();Key(EKeys::B,true);
            });
            FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([=,this]{
                const double Game=W->GetTimeSeconds()-Live->Game,Wall=FPlatformTime::Seconds()-Live->Wall;
                if(Live->Stage==0&&Game>1.2){Key(EKeys::B,false);Live->Stage=1;}
                if(Live->Stage==1&&P->DrivePhase==EQuantumPhase::Ready){Key(EKeys::LeftMouseButton,true);Live->Stage=2;}
                if(Live->Stage==2&&P->QuantumHasControl()){Key(EKeys::LeftMouseButton,false);Live->Launched=true;Live->Stage=3;}
                if((!Live->Launched&&Game<25.)||(Live->Launched&&P->QuantumHasControl()&&Wall<310.))return false;
                Key(EKeys::B,false);Key(EKeys::LeftMouseButton,false);
                const double Height=S->HeightCm(P->ShipPosition(),To)*1.e-5;
                TestTrue(TEXT("Normal cockpit input and real world ticks reach Rime"),Live->Launched&&P->LastArrival==Goal&&P->IsFlying());
                TestTrue(TEXT("Real-time and simulation clocks both meet arrival window"),Wall>=180.&&Wall<=300.&&Game>=180.&&Game<=300.);
                TestTrue(TEXT("Actual arrival at 300 km above Rime"),FMath::Abs(Height-300.)<.5);
                const FString Measured=FString::Printf(TEXT("Meridian -> Rime: %.3f real seconds, %.3f simulated seconds, %.5f km AGL"),Wall,Game,Height);
                AddInfo(Measured);FFileHelper::SaveStringToFile(Measured,*(Dir/TEXT("realtime.txt")));
                if(P->Profile.StartsWith(TEXT("SurveyTest_"))&&TestTrue(TEXT("Save isolated remote checkpoint"),P->WriteCheckpoint())){
                    const FVector Saved=P->ShipPosition();P->Destination=0;P->Ship->SetActorLocation(Old);
                    TestTrue(TEXT("Restore remote hull, clock and stable primary target"),P->ContinueCheckpoint()&&P->ShipPosition().Equals(Saved,2.)&&P->Destination==Goal);
                }
                Live->ArrivalOffset=P->ShipPosition()-S->Position(To,S->Seconds());
                return true;
            }));
            After(1.3,[=,this]{
                int Pad=0;double Lateral=0.;
                const FVector Center=S->Position(To,S->Seconds());
                const double FixRange=FVector::Distance(P->ShipPosition(),P->BeaconPosition(Goal))*.01;
                TestEqual(TEXT("Restored cockpit displays Rime"),P->DisplayBeacon(),Goal);
                TestTrue(TEXT("Ship has returned to manual flight"),P->DrivePhase==EQuantumPhase::Idle&&P->FlightSpeedMS<.01);
                TestFalse(TEXT("Planetary arrival remains free of hangar guidance"),P->PadGuidance(Pad,Lateral));
                TestTrue(TEXT("Vessel holds local position as Rime advances"),(P->ShipPosition()-Center).Equals(Live->ArrivalOffset,8.));
                // The main fix stays on the sunlit hemisphere, so it slowly moves past a parked vessel.
                const double ExpectedRange=FVector::Distance(Live->ArrivalOffset,S->PrimaryFix(To,S->Seconds())-Center)*.01;
                TestTrue(TEXT("Range to moving dayside fix matches the cockpit"),FMath::IsNearlyEqual(FixRange,ExpectedRange,.1));
                AddInfo(FString::Printf(TEXT("After release: %.3f m/s local speed, %.3f m to the rotating fix"),P->FlightSpeedMS,FixRange));
                FScreenshotRequest::RequestScreenshot(Dir/TEXT("Rime-arrival.png"),false,false);
            });
            After(.4,[=]{P->StopQuantum();P->bFlying=Flying;P->Destination=OldDestination;P->Ship->SetActorLocationAndRotation(Old,OldHull);P->SetActorLocation(OldPawn);P->UpdateViewMount();});
        }
    }
    return true;
}
#endif
