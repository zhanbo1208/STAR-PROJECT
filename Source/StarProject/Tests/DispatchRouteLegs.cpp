#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyPort.h"
#include "../SurveySettlement.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDispatchRouteLegs, "StarProject.Route.DispatchGuidance",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDispatchRouteLegs::RunTest(const FString&)
{
    auto* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    auto* PC = World ? World->GetFirstPlayerController() : nullptr;
    auto* Pilot = PC ? Cast<ASurveyPawn>(PC->GetPawn()) : nullptr;
    if (!TestNotNull(TEXT("Pilot"), Pilot) || !Pilot->Exchange || !Pilot->Quarry || !Pilot->Port) return false;
    auto* Port = Pilot->Port.Get();
    auto Stop = [Port](const TCHAR* Label) {
        return Port->Stops().IndexOfByPredicate([Label](const FInteriorStop& S) { return S.Label == Label; });
    };
    const int Trade = Stop(TEXT("Trade skywalk")), Lobby = Stop(TEXT("Civic station / lobby"));
    if (!TestTrue(TEXT("Both civic floors available"), Trade >= 0 && Lobby >= 0)) return false;
    const auto OriginalMarks = Pilot->Marks;
    const int OriginalTarget = Pilot->Destination;
    Pilot->CloseNavigation();
    Pilot->ResetDeveloperPosition();
    Pilot->SetActorLocation(Pilot->Exchange->ServicePoint());
    TestTrue(TEXT("Accept dispatch at Exchange"), Pilot->UseSurveyDesk());
    const int Dispatch = Pilot->Destination;
    const FVector Counter = Pilot->Quarry->ServicePoint();
    TestTrue(TEXT("L01 lift is the first leg"), Pilot->RouteLeg().Target.Equals(Port->StopEye(Trade), 1.));
    TestTrue(TEXT("Nearby desk prompt retains priority"), Pilot->TransitHint().Contains(TEXT("Chart quarry")));
    Pilot->SetActorLocation(Port->StopEye(Trade));
    TestTrue(TEXT("Lift instruction names the express key"), Pilot->TransitHint().Contains(TEXT("MX")));
    Pilot->SetActorLocation(Port->StopEye(Lobby));
    TestTrue(TEXT("Lobby points to express"), Pilot->RouteLeg().Target.Equals(Port->StationExit(true), 1.));
    for (int I = 0; I < ASurveyPort::HangarCount; ++I)
    {
        const FVector Pad = Port->PadPosition(I);
        Pilot->Ship->SetActorLocation(Pad + Pad.GetSafeNormal() * 220.);
        Pilot->SetActorLocation(Port->StationExit(false));
        const bool East = I >= 6;
        const int Entry = Stop(East ? TEXT("Airport / East lifts") : TEXT("Airport / West lifts"));
        const int Exit = Stop(*FString::Printf(TEXT("Hangar %02d / %s lift"), I + 1, East ? TEXT("East") : TEXT("West")));
        const FSurveyRouteLeg Leg = Pilot->RouteLeg();
        TestTrue(FString::Printf(TEXT("Correct bank and hangar %02d"), I + 1), Entry >= 0 &&
            Leg.Target.Equals(Port->StopEye(Entry), 1.) && Leg.Hint.Contains(FString::Printf(TEXT("%02d"), I + 1)));
        if (Exit == INDEX_NONE) { AddError(TEXT("Missing hangar lift")); continue; }
        Pilot->SetActorLocation(Port->StopEye(Exit));
        TestTrue(TEXT("Walk from the lift to the ship"), Pilot->RouteLeg().Target.Equals(Pilot->ShipPosition(), 1.));
    }
    TestTrue(TEXT("Guidance leaves the journal destination intact"),
        Pilot->Destination == Dispatch && Pilot->TargetPosition().Equals(Counter, 2.));
    Pilot->Destination = 0;
    TestTrue(TEXT("Manual target cancels guidance"), Pilot->RouteLeg().Label.IsEmpty());
    Pilot->Destination = Dispatch;
    Pilot->ResetDeveloperPosition();
    const FVector Bridge = Port->GetActorTransform().TransformPosition((Port->TradeHallLocal() + FVector(0,-245,1.75)) * 100.);
    Pilot->TeleportDeveloper(Bridge, Port->StopEye(Trade) - Bridge);
    Pilot->NoticeUntil = 0.;
    const bool Evidence = FParse::Param(FCommandLine::Get(), TEXT("HudEvidence"));
    auto After = [](float Delay, TFunction<void()> Action) {
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action), Delay));
    };
    After(.4f, [=] { if (Evidence) FScreenshotRequest::RequestScreenshot(TEXT("HUD-TradeLift.png"), false, false); });
    After(.2f, [=] {
        FSurveyFlightFixture::AtSeat(Pilot);
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Pressed, 1.f));
    });
    After(.4f, [=, this] {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F, IE_Released, 0.f));
        TestTrue(TEXT("Pilot sees the counter in flight"), Pilot->IsFlying() && Pilot->RouteLeg().Target.Equals(Counter, 1.));
        if (Evidence) FScreenshotRequest::RequestScreenshot(TEXT("HUD-Quarry.png"), false, false);
    });
    After(.2f, [=, this] {
        Pilot->TeleportDeveloper(Counter);
        TestTrue(TEXT("Counter completes the last walking leg"), Pilot->RouteLeg().Target.Equals(Counter, 1.));
        TestTrue(TEXT("Logging the core clears dispatch guidance"), Pilot->UseSurveyDesk() && Pilot->RouteLeg().Label.IsEmpty());
        Pilot->Marks = OriginalMarks;
        Pilot->Destination = OriginalTarget;
        Pilot->ResetDeveloperPosition();
    });
    return true;
}
#endif
