#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyFieldMap.h"
#include "../SurveyFreight.h"
#include "../SurveyOrbitalStation.h"
#include "../SurveyPort.h"
#include "../SurveySettlement.h"
#include "../SurveyTerrain.h"
#include "../GinkgoStreet.h"
#include "../StationCity.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyFieldMapTest, "StarProject.UI.FieldMap",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyFieldMapTest::RunTest(const FString&)
{
    UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    auto* PC = World ? World->GetFirstPlayerController() : nullptr;
    auto* Pilot = PC ? Cast<ASurveyPawn>(PC->GetPawn()) : nullptr;
    if (!TestNotNull(TEXT("Survey pilot"), Pilot) || !Pilot->Port || !Pilot->Quarry || !Pilot->Exchange ||
        !Pilot->OrbitalStation || !Pilot->Freight) return false;
    auto* Port = Pilot->Port.Get();
    auto* Station = Pilot->OrbitalStation.Get();
    const int SavedDestination = Pilot->Destination;
    Pilot->CloseNavigation();
    Pilot->ResetDeveloperPosition();
    Pilot->Destination = ASurveyPawn::StationBeacon;
    FSurveyFieldMap Map;
    TestTrue(TEXT("On foot by the ship"), FSurveyFieldMap::Visible(*Pilot));
    for (int I = 0; I < Port->HangarCount; ++I)
    {
        const FVector Pad = Port->PadPosition(I);
        Pilot->TeleportDeveloper(Pad + Pad.GetSafeNormal() * 175. - Port->GetActorForwardVector() * 600.);
        Map.Update(*Pilot);
        const auto Name = FString::Printf(TEXT("Hangar %02d"), I + 1);
        TestEqual(TEXT("Location is independent of the selected station beacon"), Map.Place, Name);
        TestTrue(TEXT("Player centred"), Map.Project(Map.Local(Pilot->GetActorLocation())).IsNearlyZero());
        TestTrue(TEXT("Pad is ahead of pilot"), Map.Project(Map.Local(Pad)).Y < -.01);
        TestEqual(TEXT("East in the port frame"), Map.Bearing(), 90);
        TestTrue(TEXT("Adjacent hangars included"), Map.Blocks.Num() >= 4);
        if (I < 2)
            TestEqual(TEXT("Both ships are marked from the west stands"), Map.Pins.FilterByPredicate(
                [](const FSurveyFieldMap::FPin& Pin) { return Pin.Kind == FSurveyFieldMap::ESymbol::Vessel; }).Num(), 2);
    }
    const FVector Exit = Port->StationExit(false);
    Pilot->TeleportDeveloper(Exit, Port->GetActorRightVector());
    Map.Update(*Pilot);
    TestEqual(TEXT("Airport platform"), Map.Place, FString(TEXT("Express platform")));
    TestEqual(TEXT("North in the port frame"), Map.Bearing(), 0);
    TestTrue(TEXT("Facing north puts east on the left in the port frame"), Map.Project(Map.Eye + FVector2D(1., 0.)).X < 0.);
    Pilot->bRiding = true;
    Map.Update(*Pilot);
    TestTrue(TEXT("Express passenger keeps map"), Map.Place == TEXT("Meridian Express") && FSurveyFieldMap::Visible(*Pilot));
    Pilot->bRiding = false;
    Pilot->bDrivingRover = true;
    TestFalse(TEXT("Driving a TR-06 hides map"), FSurveyFieldMap::Visible(*Pilot));
    Pilot->bDrivingRover = false;
    Pilot->TeleportDeveloper(Pilot->Exchange->ServicePoint());
    Map.Update(*Pilot);
    TestEqual(TEXT("Desk at the trade dome"), Map.Place, FString(TEXT("Geological Exchange")));
    Pilot->TeleportDeveloper(Pilot->Quarry->ServicePoint());
    Map.Update(*Pilot);
    TestEqual(TEXT("Quarry location"), Map.Place, FString(TEXT("Quarry 04")));
    TestTrue(TEXT("Terrain contours present"), Map.Lines.Num() > 0);
    const FVector RidgeNormal = FRotator(5., 19., 0.).Vector();
    const FVector Ridge = RidgeNormal * (SurveyTerrain::GroundRadius(RidgeNormal) + 175.);
    Pilot->TeleportDeveloper(Ridge);
    Map.Update(*Pilot);
    TestTrue(TEXT("Unnamed ground uses its planet and coordinates"),
        Map.Place.Equals(TEXT("Meridian"), ESearchCase::IgnoreCase) && Map.AreaCaption().Contains(TEXT("5.000° N")) &&
        Map.AreaCaption().Contains(TEXT("19.000° E")) && !Map.Lines.IsEmpty());
    TestEqual(TEXT("Location caption visible at arrival"), Map.TitleRetraction(10.), 0.);
    TestEqual(TEXT("Hold still for five full seconds"), Map.TitleRetraction(15.), 0.);
    TestTrue(TEXT("Slide through the midpoint"), FMath::IsNearlyEqual(Map.TitleRetraction(15.225), .5, .001));
    TestEqual(TEXT("Caption fully hidden"), Map.TitleRetraction(15.5), 1.);
    const auto Coordinates = Map.AreaCaption();
    Pilot->TeleportDeveloper(Ridge + FVector::ZAxisVector * 6000., -Port->GetActorRightVector());
    Map.Update(*Pilot);
    TestTrue(TEXT("Moving within the same wilderness keeps caption hidden"),
        Coordinates != Map.AreaCaption() && Map.TitleRetraction(17.) == 1.);
    Map.ResetArrival();
    TestEqual(TEXT("Returning to walking mode gets a fresh caption"), Map.TitleRetraction(18.), 0.);
    const auto* Mine = Pilot->Freight->Sites().FindByPredicate([](const auto& Site) { return !Site.Hub(); });
    if (TestNotNull(TEXT("Mine in the freight catalog"), Mine))
    {
        Pilot->TeleportDeveloper(Mine->Desk());
        Map.Update(*Pilot);
        TestEqual(TEXT("Freight name from catalog"), Map.Place, Mine->Name);
    }
    const FVector Street = GinkgoStreet::Eye() * 100.;
    for (int I = 0; I < GinkgoStreet::Stops; ++I)
    {
        const auto Deck = GinkgoStreet::Frame(I) * Station->WheelFrame();
        Pilot->TeleportDeveloper(Deck.TransformPosition(Street), Deck.TransformVectorNoScale(GinkgoStreet::Look()));
        Map.Update(*Pilot);
        TestTrue(TEXT("West Line stop matches the rotating street"), Map.Area.Contains(FString::Printf(TEXT("L%02d"), I + 1)));
        const double Start = 30. + I * 12.;
        TestEqual(TEXT("New stop shows its name"), Map.TitleRetraction(Start), 0.);
        TestEqual(TEXT("Name stays hidden while lingering"), Map.TitleRetraction(Start + 6.), 1.);
        TestTrue(TEXT("Rotating plan is in deck metres"), Map.Eye.Equals(FVector2D(Street) * .01, .01));
        const auto IsRail = [](const auto& Line) { return Line.Kind == FSurveyFieldMap::EFeature::Rail; };
        TestFalse(TEXT("Rail hidden on upper deck"), Map.Lines.ContainsByPredicate(IsRail));
        const FVector Landing(12.37, GinkgoStreet::CommonsY, 1.75 - GinkgoStreet::ServiceDrop);
        Pilot->TeleportDeveloper(Deck.TransformPosition(Landing * 100.));
        Map.Update(*Pilot);
        TestTrue(TEXT("Local rail shown on platform"), Map.Lines.ContainsByPredicate(IsRail));
        TestEqual(TEXT("Same name on a new floor restarts caption"), Map.TitleRetraction(Start + 7.), 0.);
    }
    Pilot->TeleportDeveloper(Station->GetActorTransform().TransformPosition(FVector(424.29,44.2,91.82) * 100.));
    Map.Update(*Pilot);
    TestEqual(TEXT("Fixed station hall"), Map.Place, FString(TEXT("Central Hall")));
    Pilot->ResetDeveloperPosition();
    FSurveyFlightFixture::AtSeat(Pilot);
    Map.Update(*Pilot);
    TestTrue(TEXT("Cabin before boarding"), FSurveyFieldMap::Visible(*Pilot) && Map.Place == TEXT("Crew cabin") && Map.Range < 10.);
    Pilot->bFlying = true;
    TestFalse(TEXT("Pilot seat hides map"), FSurveyFieldMap::Visible(*Pilot));
    Pilot->bFlying = false;
    Pilot->ResetDeveloperPosition();
    Pilot->OpenNavigation();
    TestFalse(TEXT("No map behind a full screen menu"), FSurveyFieldMap::Visible(*Pilot));
    Pilot->CloseNavigation();
    Pilot->Destination = SavedDestination;

    if (FParse::Param(FCommandLine::Get(), TEXT("FieldMapEvidence")))
    {
        auto After = [](float Delay, TFunction<void()> Action)
        {
            FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action), Delay));
        };
        auto Shot = [=](const TCHAR* Name, TFunction<void()> Pose)
        {
            After(.25f, [=] { Pose(); Pilot->NoticeUntil = 0.; });
            After(.65f, [=] { FScreenshotRequest::RequestScreenshot(Name, false, false); });
        };
        Shot(TEXT("Field-Hangar.png"), [=] { Pilot->Destination = 0; Pilot->ResetDeveloperPosition(); });
        Shot(TEXT("Field-Apron.png"), [=] {
            const FVector Pad = Port->PadPosition(0);
            const FVector Eye = Pad + Pad.GetSafeNormal() * 175. + Port->GetActorForwardVector() * 1360. - Port->GetActorRightVector() * 1570.;
            Pilot->TeleportDeveloper(Eye, Pilot->ShipPosition() - Eye);
        });
        Shot(TEXT("Field-Cabin.png"), [=] { FSurveyFlightFixture::AtSeat(Pilot); });
        Shot(TEXT("Field-Ridge.png"), [=] { Pilot->TeleportDeveloper(Ridge); });
        Shot(TEXT("Field-Quarry.png"), [=] { Pilot->TeleportDeveloper(Pilot->Quarry->ServicePoint()); });
        Shot(TEXT("Field-Exchange.png"), [=] { Pilot->TeleportDeveloper(Pilot->Exchange->ServicePoint()); });
        auto Arrival = MakeShared<double>(0.);
        Shot(TEXT("Field-Ginkgo.png"), [=] {
            const auto Deck = GinkgoStreet::Frame() * Station->WheelFrame();
            Pilot->TeleportDeveloper(Deck.TransformPosition(Street), Deck.TransformVectorNoScale(GinkgoStreet::Look()));
            *Arrival = World->GetTimeSeconds();
        });
        if (FParse::Param(FCommandLine::Get(), TEXT("ArrivalEvidence")))
        {
            auto CaptureAt = [=, this](double Seconds, const TCHAR* Name) {
                FSurveyFlightFixture::When(World, [=] { return World->GetTimeSeconds() - *Arrival >= Seconds; },
                    [=, this] {
                        AddInfo(FString::Printf(TEXT("%s at %.3f s"), Name, World->GetTimeSeconds() - *Arrival));
                        FScreenshotRequest::RequestScreenshot(Name, false, false);
                    }, 6.f);
            };
            CaptureAt(4.88, TEXT("Field-Hold.png"));
            CaptureAt(5.21, TEXT("Field-Slide.png"));
            CaptureAt(5.65, TEXT("Field-Clear.png"));
        }
        Shot(TEXT("Field-Platform.png"), [=] {
            const auto Deck = GinkgoStreet::LowerFrame() * Station->WheelFrame();
            Pilot->TeleportDeveloper(Deck.TransformPosition(FVector(12.37, GinkgoStreet::CommonsY, 1.75) * 100.), Deck.GetUnitAxis(EAxis::X));
        });
        if (FParse::Param(FCommandLine::Get(), TEXT("ArrivalEvidence")))
        {
            Shot(TEXT("Field-Train.png"), [=] {
                const auto Train = Station->City->TrainFrame();
                Pilot->TeleportDeveloper(Train.TransformPosition({0., 0., 175.}), Train.GetUnitAxis(EAxis::Y));
            });
        }
        Shot(TEXT("Field-Station.png"), [=] {
            const auto Fixed = Station->GetActorTransform();
            Pilot->TeleportDeveloper(Fixed.TransformPosition(FVector(424.29,44.2,91.82) * 100.),
                Fixed.TransformVectorNoScale(FVector(28., 7., 4.)));
        });
        After(.25f, [=] { Pilot->Destination = SavedDestination; Pilot->ResetDeveloperPosition(); });
    }
    return true;
}
#endif
