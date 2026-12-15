#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "../StationCity.h"
#include "../StationResidence.h"
#include "../SurveyOrbitalStation.h"
#include "../RailDisplay.h"
#include "Components/WidgetComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRailDisplayTest, "StarProject.UI.RailDisplays",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FRailDisplayTest::RunTest(const FString&)
{
    using namespace GinkgoStreet;
    UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    auto* PC = World ? World->GetFirstPlayerController() : nullptr;
    auto* Pilot = PC ? Cast<ASurveyPawn>(PC->GetPawn()) : nullptr;
    if (!TestNotNull(TEXT("Local passenger"), Pilot)) return false;
    TActorIterator<ASurveyOrbitalStation> It(World);
    if (!It || !It->City || !It->City->Ready()) return false;
    auto* Station = *It;
    auto* City = Station->City.Get();
    TInlineComponentArray<UWidgetComponent*> Screens(Station);
    int Ends = 0, Diagrams = 0, Doors = 0;
    for (auto* Screen : Screens)
    {
        const bool End = Screen->ComponentHasTag(TEXT("RailTerminus"));
        if (End) ++Ends;
        else if (Screen->ComponentHasTag(TEXT("RailDiagram"))) ++Diagrams;
        else if (Screen->ComponentHasTag(TEXT("RailDoors"))) ++Doors;
        else continue;
        TestTrue(TEXT("Physical display, no input or collision"), Screen->GetWidgetSpace() == EWidgetSpace::World &&
            Screen->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Screen->GetSlateWidget().IsValid());
        auto* Parent = Screen->GetAttachParent();
        TestTrue(TEXT("Rigid mount inside train"), Parent && (Parent == City->Car.Get() ||
            Parent->GetComponentTransform().Equals(City->LocalFrame(), .01)));
    }
    TestEqual(TEXT("Both ends of each coach"), Ends, 6);
    TestEqual(TEXT("Over doorways, facing doorways and Crossline centre"), Diagrams, 9);
    TestEqual(TEXT("Crossline door indicator"), Doors, 1);

    const int WestHome = City->WestLine.At, Direction = City->WestLine.Direction, CrossHome = City->At;
    auto Restore = [=]
    {
        City->RestoreLocal(WestHome, Direction);
        City->RestoreTrain(MeridianCity::StopId(CrossHome));
    };
    for (int From : {0, Stops-1})
    {
        const int To = Stops - 1 - From;
        City->RestoreLocal(From);
        auto& Line = City->WestLine;
        Line.Request(To);
        TestEqual(TEXT("Closing status"), FRailDisplay::Read(*City, true).Status(), FString(TEXT("CLOSING")));
        Line.Advance(FGinkgoLine::Slide + 23.1, false);
        const auto Ride = FRailDisplay::Read(*City, true);
        TestTrue(TEXT("Direct service shows target, speed, position and rounded arrival"),
            Ride.Stop(Ride.Target) == StopName(To) && Ride.Kmh > 0 && Ride.Seconds == 52 &&
            Ride.Position == Line.Position && Ride.Position > 0. && Ride.Position < Stops-1);
        Line.Advance(52., false);
        TestEqual(TEXT("Opening status"), FRailDisplay::Read(*City, true).Status(), FString(TEXT("OPENING")));
        Line.Advance(FGinkgoLine::Slide, false);
        TestEqual(TEXT("Arrival clears countdown"), FRailDisplay::Read(*City, true).Status(), FString(TEXT("DOORS OPEN")));
    }
    City->RestoreTrain(MeridianCity::StopId(2));
    const auto Return = FRailDisplay::Read(*City, false);
    TestTrue(TEXT("Open train advertises the other terminus"), Return.Target == 0 && Return.Position == 1. && Return.Seconds == 22);
    City->Depart();
    City->Advance(MeridianCity::GateSeconds + 9.4);
    const auto Cross = FRailDisplay::Read(*City, false);
    TestTrue(TEXT("Return trip travels towards A"), Cross.Kmh > 0 && Cross.Position < 1. && Cross.Seconds == 49 &&
        Cross.Stop(Cross.Target) == TEXT("GLASS GARDEN"));
    Restore();
    if (!FParse::Param(FCommandLine::Get(), TEXT("RailEvidence"))) return true;

    auto After = [](float Delay, TFunction<void()> Action)
    {
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action), Delay));
    };
    auto Shot = [=](const TCHAR* Name, TFunction<void()> Pose)
    {
        After(.15f, [=]{ Pose(); Pilot->NoticeUntil = 0.; });
        After(.9f, [=]{ FScreenshotRequest::RequestScreenshot(Name, false, false); });
    };
    auto Look = [=](FTransform Train, FVector Eye, FVector Forward)
    {
        Pilot->TeleportDeveloper(Train.TransformPosition(Eye * 100.), Train.TransformVectorNoScale(Forward));
    };
    Shot(TEXT("Rail-Board.png"), [=] {
        City->RestoreLocal(0);
        Look(City->LocalFrame(), {LocalRailX-.42, CommonsY, 1.94}, FVector::XAxisVector);
    });
    Shot(TEXT("Rail-West.png"), [=] {
        City->WestLine.Request(4);
        City->Advance(FGinkgoLine::Slide + 22.2);
        Look(City->LocalFrame(), {LocalRailX+.39, CommonsY + .16, 1.94}, -FVector::XAxisVector);
    });
    Shot(TEXT("Rail-Aisle.png"), [=] {
        Look(City->LocalFrame(), {LocalRailX, FirstCarY, 1.94}, FVector::YAxisVector);
    });
    Shot(TEXT("Rail-Second.png"), [=] {
        Look(City->LocalFrame(), {LocalRailX-.4, SecondCarY + DoorOffset - .56, 1.94}, FVector(1.,.26,0.));
    });
    Shot(TEXT("Rail-Seated.png"), [=,this] {
        auto* Residence = Station->Residence.Get();
        const auto* Seat = Residence->Layout().Find(TEXT("LOCAL/01/R08"));
        if (!TestNotNull(TEXT("West Line seat"), Seat)) return;
        const auto Wheel = Station->WheelFrame();
        Pilot->TeleportDeveloper(Wheel.TransformPosition(Seat->Approach), Wheel.TransformVectorNoScale(Seat->Facing));
        FString Reply;
        TestTrue(TEXT("Seat can still be used"), Residence->Use(*Seat, Seat->Approach, Reply));
    });
    Shot(TEXT("Rail-Arrived.png"), [=] { City->Advance(55.); });
    Shot(TEXT("Rail-Crossline.png"), [=] {
        City->RestoreTrain(MeridianCity::StopId(1));
        Look(City->TrainFrame(), {-.75,0,1.75}, FVector::XAxisVector);
    });
    Shot(TEXT("Rail-Window.png"), [=] {
        City->Depart();
        City->Advance(14.);
        Look(City->TrainFrame(), {0.,0.,1.75}, FVector::YAxisVector);
    });
    Shot(TEXT("Rail-CrossRide.png"), [=] {
        Look(City->TrainFrame(), {-.54,-.74,1.75}, FVector(1.,.3,0.));
    });
    After(.4f, [=]{ Pilot->ResetDeveloperPosition(); Restore(); });
    return true;
}
#endif
