#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyFreight.h"
#include "../SurveyOrbitalStation.h"
#include "../SurveyPort.h"
#include "../SurveySettlement.h"
#include "../SurveyTerrain.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TargetPoint.h"
#include "Components/WidgetComponent.h"
#include "EngineUtils.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuantumNetworkTest,"StarProject.Flight.QuantumBeaconNetwork",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FQuantumNetworkTest::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=W?W->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Pilot"),P) || !TestNotNull(TEXT("Network"),P->Freight.Get())) return false;
    TMap<FString,FVector> Sites;
    for(const auto& S:P->Freight->Sites()) Sites.Add(TEXT("Freight/")+S.Code,S.Pad());
    const auto Config=FFreightSettings::Read();
    TestEqual(TEXT("Every configured freight facility exists"),Sites.Num(),Config.Hubs+Config.Medium+Config.Small);
    Sites.Add(TEXT("Quantum/City"),P->Port->StationExit(true));
    Sites.Add(TEXT("Quantum/Spaceport"),P->Port->PadPosition(0));
    Sites.Add(TEXT("Quantum/Station"),P->OrbitalStation->GetActorLocation());
    for(TActorIterator<ASurveySettlement> It(W);It;++It)
        Sites.Add(It->IsQuarry()?TEXT("Quantum/Quarry04"):TEXT("Quantum/Exchange"),It->ServicePoint());
    for(TActorIterator<ATargetPoint> It(W);It;++It) Sites.Add(TEXT("Survey/")+It->GetName(),It->GetActorLocation());
    TestEqual(TEXT("One beacon per map location"),P->QuantumBeacons.Num(),Sites.Num());
    TSet<int> Ids;
    for(const auto& B:P->QuantumBeacons)
    {
        const auto* Actual=Sites.Find(B.Source);
        TestTrue(TEXT("Matches surveyed world position: ")+B.Label,Actual && Actual->Equals(P->BeaconPosition(B.Id),.01));
        Sites.Remove(B.Source); Ids.Add(B.Id);
    }
    TestTrue(TEXT("No missing fixes or duplicate identities"),Sites.IsEmpty() && Ids.Num()==P->QuantumBeacons.Num());
    const auto OldMarks=P->Marks;
    const int OldDestination=P->Destination;
    P->ResetDeveloperPosition(); FSurveyFlightFixture::AtSeat(P);
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Pressed,1.f));
    auto After=[](float Sec,TFunction<void()> Fn){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Fn),Sec));
    };
    After(.2f,[=,this]{
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Released,0.f));
        TestTrue(TEXT("Real seat interaction enabled flight"),P->IsFlying());
    });
    auto Aim=[P](FVector Eye,FVector Fix,double Roll=0.){
        const FQuat Q=FRotationMatrix::MakeFromX(Fix-Eye).ToQuat()*FQuat(FVector::ForwardVector,Roll);
        const FVector Origin=Eye-Q.RotateVector(SurveyVessel::SeatEye);
        P->SetActorLocationAndRotation(Origin,Q); P->Ship->SetActorLocationAndRotation(Origin,Q);
    };
    auto Prepare=[P]{
        P->StopQuantum(); P->Destination=0;
        P->TickQuantum(false,false,0,.1f);
        for(int I=0;I<11;++I) P->TickQuantum(true,false,0,.1f);
        P->TickQuantum(false,false,0,.1f);
    };
    int PairCount=0, Curves=0;
    double Shortest=DBL_MAX,Longest=0.,WorstKink=0.,MinimumGround=DBL_MAX,WorstSpeedError=0.;
    for(const auto& Origin:P->QuantumBeacons)
        for(const auto& Destination:P->QuantumBeacons)
        {
            if(Origin.Id==Destination.Id) continue;
            const FVector Start=Origin.Position+Origin.Position.GetSafeNormal()*40.e5;
            const FVector Target=P->BeaconPosition(Destination.Id);
            if(FVector::Dist(Start,Target)<P->QuantumMinRangeKm*1.e5) continue;
            const auto Route=P->PlanQuantumRoute(Start,Target);
            ++PairCount;Curves+=Route.Angle>0.;
            Shortest=FMath::Min(Shortest,Route.Duration);Longest=FMath::Max(Longest,Route.Duration);
            TestTrue(TEXT("Route ends on the destination release sphere"),FMath::IsNearlyEqual(FVector::Dist(Route.End,Target),15.e5,.01));
            FVector Last=Route.Direction(0.);
            FVector PreviousPoint=Start;
            const double ExpectedStep=Route.LengthCm()/240.;
            for(int I=0;I<=240;++I)
            {
                const double Fraction=double(I)/240.;
                const FVector Point=Route.Position(Fraction),Direction=Route.Direction(Fraction);
                if(I>0)
                    WorstSpeedError=FMath::Max(WorstSpeedError,FMath::Abs(FVector::Dist(PreviousPoint,Point)/ExpectedStep-1.));
                PreviousPoint=Point;
                MinimumGround=FMath::Min(MinimumGround,Point.Size()-SurveyTerrain::GroundRadius(Point));
                WorstKink=FMath::Max(WorstKink,FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Last.Dot(Direction),-1.,1.))));
                Last=Direction;
            }
        }
    AddInfo(FString::Printf(TEXT("%d facility pairs (%d curved), %.2f to %.2f s, largest sampled tangent change %.3f deg, minimum AGL %.2f km"),
        PairCount,Curves,Shortest,Longest,WorstKink,MinimumGround/1.e5));
    TestTrue(TEXT("Every eligible facility pair stays clear and within the travel window"),
        PairCount>0 && Curves>0 && Shortest>=10. && Longest<=15. && MinimumGround>160. && WorstKink<4.);
    AddInfo(FString::Printf(TEXT("Largest deviation from cruise speed across all 240 intervals per route: %.3f%%"),WorstSpeedError*100.));
    TestTrue(TEXT("Straight and curved routes cover equal distances in equal times"),WorstSpeedError<.005);
    auto Completed=MakeShared<int>(0);
    // Each run advances the same drive, input gates, collision sweeps and arrival
    // code as the pawn tick. Fixed input intervals avoid a 20-minute real-time wait.
    for(const auto& B:P->QuantumBeacons)
    {
        After(0.f,[=,this]{
            const FVector Fix=P->BeaconPosition(B.Id),Up=Fix.GetSafeNormal();
            for(const double Km:{21.5,40.})
            {
                Aim(Fix+Up*Km*1.e5,Fix,1.19);
                Prepare();
                TArray<QuantumSight::FMarker> Markers;
                P->QuantumMarkers(Markers);
                const auto* Mark=Markers.FindByPredicate([&](const auto& M){return M.Id==B.Id;});
                const bool Available=Km>25.;
                TestTrue(B.Label+TEXT(" / projected on correct bearing and colour"),
                    Mark && Mark->Anchor.Equals(QuantumSight::Centre,.04) && Mark->Available==Available);
                TestEqual(B.Label+TEXT(" / closest true sight"),P->AimedBeacon,B.Id);
                if(!Available)
                {
                    for(int I=0;I<82;++I) P->TickQuantum(false,true,0,.1f);
                    TestTrue(B.Label+TEXT(" / nearby jump inhibited"),P->CalibrationFraction()==0. && P->QuantumPhase()==EQuantumPhase::Calibrating);
                    continue;
                }
                for(int I=0;I<61;++I) P->TickQuantum(false,true,0,.1f);
                TestTrue(B.Label+TEXT(" / calibration requires a fresh launch press"),P->QuantumPhase()==EQuantumPhase::Ready);
                P->TickQuantum(false,false,0,.1f);
                for(int I=0;I<11;++I) P->TickQuantum(false,true,0,.1f);
                TestTrue(B.Label+TEXT(" / launch"),P->QuantumPhase()==EQuantumPhase::Travelling && P->DriveTarget==B.Id);
                double Transit=P->DriveTime;
                for(int I=0;I<300 && P->QuantumPhase()==EQuantumPhase::Travelling;++I)
                {
                    const float Step=I%2 ? .16f : .04f;
                    Transit+=Step;
                    P->TickQuantum(false,false,0,Step);
                }
                TestTrue(B.Label+TEXT(" / native drive releases in 10-15 seconds"),Transit>=10. && Transit<=15.);
                const bool Reached=P->QuantumPhase()==EQuantumPhase::Idle && P->LastArrival==B.Id &&
                    FMath::IsNearlyEqual(FVector::Dist(P->ShipPosition(),Fix)*1.e-5,15.,.01) && P->PlottedBeacon()==B.Id;
                TestTrue(B.Label+TEXT(" / arrived at matching facility"),Reached);
                TestTrue(B.Label+TEXT(" / hull and instruments stop on the release frame"),
                    P->HullVelocity.IsZero() && P->RollRate==0. && P->FlightSpeedMS==0. && P->VerticalSpeed==0.);
                if(Reached) ++*Completed;
            }
        });
    }
    After(.05f,[=,this]{
        AddInfo(FString::Printf(TEXT("%d of %d distinct destinations calibrated, launched and arrived"),*Completed,P->QuantumBeacons.Num()));
        // Sight directly along the line shared by two close real-world facilities.
        const FVector City=P->BeaconPosition(P->CityBeacon), Exchange=P->Exchange->ServicePoint();
        const FVector Eye=City+(City-Exchange).GetSafeNormal()*3.e8;
        Aim(Eye,Exchange);Prepare();
        TSet<int> CycleIds;
        const int First=P->AimedBeacon;
        for(int I=0;I<P->QuantumBeacons.Num();++I)
        {
            CycleIds.Add(P->AimedBeacon);
            for(int J=0;J<15;++J) P->TickQuantum(false,false,0,.1f);
            P->TickQuantum(false,true,1,.1f);
            TestTrue(TEXT("Cycling starts a fresh calibration and launch hold"),P->CalibrationTime<=.101 && P->HoldLaunch==0.);
            if(P->AimedBeacon==First) break;
        }
        const auto* ExchangeBeacon=P->QuantumBeacons.FindByPredicate([](const auto& B){return B.Source==TEXT("Quantum/Exchange");});
        TestTrue(TEXT("Both coincident locations can be individually selected"),ExchangeBeacon && CycleIds.Contains(P->CityBeacon) && CycleIds.Contains(ExchangeBeacon->Id));
        TArray<QuantumSight::FMarker> Markers;
        P->QuantumMarkers(Markers);
        bool Separated=true;
        for(int I=0;I<Markers.Num();++I) for(int J=0;J<I;++J)
            Separated &= FVector2D::Distance(Markers[I].Centre,Markers[J].Centre)>=Markers[I].Radius+Markers[J].Radius;
        TestTrue(TEXT("Crowded visible symbols have separate outlines"),Separated);
        AddInfo(FString::Printf(TEXT("Aligned group %d, visible distinct markers %d"),CycleIds.Num(),Markers.Num()));
    });
    After(.05f,[=,this]{
        const FVector City=P->BeaconPosition(P->CityBeacon);
        const FVector Eye=City+City.GetSafeNormal()*14.e5;
        const FQuantumBeacon* Remote=nullptr;
        for(const auto& B:P->QuantumBeacons)
            if(B.Source.StartsWith(TEXT("Freight/")) && (!Remote ||
                FVector::DistSquared(B.Position,Eye)>FVector::DistSquared(Remote->Position,Eye))) Remote=&B;
        if(!TestNotNull(TEXT("Far hemisphere freight station"),Remote)) return;
        Aim(Eye,Remote->Position);Prepare();
        for(int I=0;I<61;++I) P->TickQuantum(false,false,0,.1f);
        P->HullVelocity=P->Ship->GetActorRightVector()*25000.;
        P->RollRate=40.;
        P->MouseBank=8.;
        for(int I=0;I<11;++I) P->TickQuantum(false,true,0,.1f);
        const int Target=P->DriveTarget;
        TestEqual(TEXT("Free aim acquires the distant region without a plotted route"),Target,Remote->Id);
        TestTrue(TEXT("Quantum takes over translation and rotation from manual cruise"),
            P->HullVelocity.IsZero() && P->RollRate==0. && P->MouseBank==0. &&
            P->Ship->GetActorForwardVector().Equals(P->DriveRoute.Direction(P->DriveTime/P->DriveRoute.Duration),.0001));
        double MinClearance=DBL_MAX;
        int Steps=0;
        while(P->QuantumPhase()==EQuantumPhase::Travelling && Steps++<4000)
        {
            P->TickQuantum(false,false,1,.1f);
            MinClearance=FMath::Min(MinClearance,P->ShipPosition().Size()-SurveyTerrain::GroundRadius(P->ShipPosition()));
        }
        TestTrue(TEXT("Planet-spanning journey clears terrain and retains launch target"),
            P->LastArrival==Remote->Id && P->PlottedBeacon()==Remote->Id && MinClearance>0. &&
            FMath::IsNearlyEqual(FVector::Distance(P->ShipPosition(),Remote->Position)*1.e-5,15.,.01));
        AddInfo(FString::Printf(TEXT("Far route to %s from %.1f km, %d steps, minimum terrain clearance %.1f km"),
            *Remote->Label,FVector::Distance(Eye,Remote->Position)*1.e-5,Steps,MinClearance*1.e-5));
    });
    const auto Sample=P->QuantumBeacons.FindByPredicate([](const auto& B){return B.Source.StartsWith(TEXT("Freight/"));});
    if(Sample)
    {
        const FQuantumBeacon Examples[]={*Sample,*P->FindQuantumBeacon(P->CityBeacon),*P->FindQuantumBeacon(P->StationBeacon)};
        for(const auto& B:Examples) for(bool Near:{false,true})
        {
            After(.06f,[=]{
                const FVector Fix=P->BeaconPosition(B.Id);
                Aim(Fix+Fix.GetSafeNormal()*(Near?21.5e5:40.e5),Fix); Prepare();
            });
            After(.24f,[=,this]{
                auto* Glass=FindObjectFast<UWidgetComponent>(P->Ship,TEXT("CockpitHologram"));
                if(!TestNotNull(TEXT("Physical HUD projector"),Glass)) return;
                TArray<QuantumSight::FMarker> Markers;
                P->QuantumMarkers(Markers);
                double Worst=0.;
                const FVector2D Pivot=Glass->GetPivot()*Glass->GetDrawSize();
                for(const auto& M:Markers)
                {
                    const FVector2D Offset=M.Anchor-Pivot;
                    const FVector Ink=Glass->GetComponentTransform().TransformPosition({0.,-Offset.X,-Offset.Y});
                    FVector2D Place,ProjectedInk;
                    if(!PC->ProjectWorldLocationToScreen(P->BeaconPosition(M.Id),Place) || !PC->ProjectWorldLocationToScreen(Ink,ProjectedInk))
                    {AddError(TEXT("Visible HUD mark failed projection"));return;}
                    Worst=FMath::Max(Worst,FVector2D::Distance(Place,ProjectedInk));
                }
                TestTrue(TEXT("World targets and their glass anchors project to the same screen pixel"),Worst<.1);
                AddInfo(FString::Printf(TEXT("%s / %s: %d HUD anchors, max projection error %.4f px"),
                    *B.Label,Near?TEXT("near"):TEXT("available"),Markers.Num(),Worst));
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("QuantumSight_%d_%s.png"),B.Id,Near?TEXT("Near"):TEXT("Available")),false,false);
            });
        }
    }
    After(.15f,[=,this]{
        TestTrue(TEXT("Nearby station and distant city share the aim cone"),P->AimedBeacon==P->StationBeacon && P->CycleChoiceCount>=2);
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseScrollDown,IE_Pressed,1.f));
    });
    After(.15f,[=,this]{
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseScrollDown,IE_Released,0.f));
        TestTrue(TEXT("Wheel can select an available destination behind a red station"),
            P->AimedBeacon!=P->StationBeacon && P->AimedBeacon==P->DriveTarget && P->CalibrationFraction()>0.);
    });
    After(.3f,[=]{P->StopQuantum();P->Marks=OldMarks;P->Destination=OldDestination;P->ResetDeveloperPosition();});
    return true;
}
#endif
