#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "../SurveyPort.h"
#include "../SurveyRover.h"
#include "SurveyFlightFixture.h"
#include "SurveyTestUI.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "PhysicsEngine/BodySetup.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyRoverDrive, "StarProject.Rover.DriveRoundTrip",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyRoverDrive::RunTest(const FString& Parameters)
{
    UWorld* World = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
    ASurveyPawn* Pilot = PC ? Cast<ASurveyPawn>(PC->GetPawn()) : nullptr;
    if (!TestNotNull(TEXT("Survey player"), Pilot)) return false;
    TActorIterator<ASurveyRover> Rovers(World);
    ASurveyRover* Rover = Rovers ? *Rovers : nullptr;
    if (!TestNotNull(TEXT("TR-06 with its cooked mesh parks near the new game spawn"), Rover)) return false;
    TActorIterator<ASurveyPort> Ports(World);
    if (!TestTrue(TEXT("Meridian Port loaded"), bool(Ports))) return false;
    const FVector Delta = Rover->GetActorLocation() - (*Ports)->PadPosition(0);
    const double SouthM = -Delta.Dot((*Ports)->GetActorRightVector()) * .01;
    TestTrue(TEXT("Parked outside the south wall of Hangar 01"), SouthM > 60. && Delta.Size() < 10500.);
    AddInfo(FString::Printf(TEXT("Rover parked %.1f m south of Hangar 01"), SouthM));
    FCollisionQueryParams SkyParams(SCENE_QUERY_STAT(TR06OpenSky), false, Rover);
    SkyParams.AddIgnoredActor(Pilot);
    TestFalse(TEXT("Parking place is open to the sky"), World->LineTraceTestByChannel(Rover->DriverEye(),
        Rover->DriverEye() + Rover->GetActorUpVector() * 20000., ECC_GameTraceChannel1, SkyParams));
    auto* Component = CastChecked<UStaticMeshComponent>(Rover->GetRootComponent());
    UStaticMesh* Model = Component->GetStaticMesh();
    if (!TestNotNull(TEXT("Cooked vehicle mesh"), Model) || !TestNotNull(TEXT("Cooked collision"), Model->GetBodySetup())) return false;
    TestEqual(TEXT("Vehicle convex hulls"), Model->GetBodySetup()->AggGeom.ConvexElems.Num(), 38);
    TestEqual(TEXT("Material slots"), Component->GetNumMaterials(), 16);
    for (int32 I = 0; I < Component->GetNumMaterials(); ++I)
        TestNotNull(*FString::Printf(TEXT("Material slot %d"), I), Component->GetMaterial(I));
    FVector BoardingEye;
    if (!TestTrue(TEXT("At least one safe boarding side"), Rover->FindExit(*Pilot, 1., BoardingEye))) return false;

    const FVector Origin = Rover->GetActorLocation();
    const auto CoastStart = MakeShared<FVector>(FVector::ZeroVector);
    const FVector Forward = Rover->GetActorForwardVector();
    auto Key = [PC](const FKey& K, bool Down)
    {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f));
    };
    auto After = [](float Seconds, TFunction<void()> Action)
    {
        FAutomationTestFramework::Get().EnqueueLatentCommand(
            MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action), Seconds));
    };
    Key(EKeys::F10, true);
    After(.25f, [=, this]
    {
        Key(EKeys::F10, false);
        const auto Entry = SurveyTestUI::FindButton(GEngine->GameViewport->GetWindow().ToSharedRef(), TEXT("TR-06 / ground vehicle"));
        if (!TestTrue(TEXT("TR-06 destination is available in the F10 menu"), Entry.IsValid())) return;
        Entry->SimulateClick();
        TestTrue(TEXT("Fast travel arrives at the boarding step"), Pilot->GetActorLocation().Equals(BoardingEye, 2.));
    });
    After(.18f, [=]{ Key(EKeys::F, true); });
    After(.18f, [=, this]
    {
        Key(EKeys::F, false);
        TestTrue(TEXT("Normal interact input enters driver's seat"), Pilot->IsDrivingRover());
        *CoastStart = FSurveyFlightFixture::StartUncrewedCoast(Pilot);
        TestTrue(TEXT("Pilot is at the authored eye socket"), Pilot->GetActorLocation().Equals(Rover->DriverEye(), 1.));
        Key(EKeys::W, true);
        Key(EKeys::V, true);
    });
    After(.5f, [=, this]
    {
        auto* Camera = Pilot->FindComponentByClass<UCameraComponent>();
        TestTrue(TEXT("V moves the camera outside the hull"), Camera &&
            FVector::Dist(Camera->GetComponentLocation(), Rover->DriverEye()) > 300.);
        FString Shot;
        if (FParse::Value(FCommandLine::Get(), TEXT("TR06View="), Shot))
            FScreenshotRequest::RequestScreenshot(Shot, false, false);
    });
    auto DistanceDriven = [=]{ return (Rover->GetActorLocation() - Origin).Dot(Forward); };
    FSurveyFlightFixture::When(World, [=]{ return DistanceDriven() >= 600.; }, [=, this]
    {
        Key(EKeys::W, false);
        TestTrue(TEXT("Unattended ship keeps coasting while the rover is driven"),
            FVector::Dist(Pilot->ShipPosition(), *CoastStart) > 5.);
        TestTrue(TEXT("TR-06 drives six metres along the surface"), DistanceDriven() >= 600.);
        AddInfo(FString::Printf(TEXT("Driven %.2f m forward"), DistanceDriven() * .01));
        TestTrue(TEXT("Seat follows moving chassis"), Pilot->GetActorLocation().Equals(Rover->DriverEye(), 1.));
        Key(EKeys::SpaceBar, true);
        Key(EKeys::F, true);
    }, 10.f);
    After(.12f, [=, this]
    {
        Key(EKeys::F, false);
        Key(EKeys::V, false);
        TestTrue(TEXT("Exit is refused while the rover is moving"), Pilot->IsDrivingRover());
    });
    FSurveyFlightFixture::When(World, [=]{ return FMath::Abs(Rover->SpeedCmPerSecond()) < 2.; }, [=, this]
    {
        Key(EKeys::SpaceBar, false);
        TestTrue(TEXT("Parking brake brings rover to rest"), FMath::Abs(Rover->SpeedCmPerSecond()) < 2.);
        Key(EKeys::D, true);
    });
    After(.8f, [=, this]
    {
        Key(EKeys::D, false);
        TestTrue(TEXT("Tracks turn the stopped vehicle"), Rover->GetActorForwardVector().Dot(Forward) < .99);
        Key(EKeys::S, true);
    });
    After(.8f, [=, this]
    {
        Key(EKeys::S, false);
        TestTrue(TEXT("Vehicle reverses under power"), Rover->SpeedCmPerSecond() < -20.);
        Key(EKeys::SpaceBar, true);
    });
    After(1.1f, [=, this]
    {
        Key(EKeys::SpaceBar, false);
        Key(EKeys::F, true);
    });
    After(.18f, [=, this]
    {
        Key(EKeys::F, false);
        TestFalse(TEXT("Interact exits after stopping"), Pilot->IsDrivingRover());
        TestTrue(TEXT("Player is on foot beside the rover"), FVector::Dist(Pilot->GetActorLocation(), Rover->DriverEye()) > 195.);
        TestTrue(TEXT("Pilot remains outside the ship"), !Pilot->InCabin() && !Pilot->IsFlying());

        const FVector Start = Rover->GetActorLocation();
        const FVector Ahead = Rover->GetActorForwardVector();
        auto* Barrier = World->SpawnActor<AActor>();
        auto* Panel = NewObject<UBoxComponent>(Barrier);
        Barrier->SetRootComponent(Panel);
        Panel->SetBoxExtent(FVector(10., 400., 200.));
        Panel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Panel->SetCollisionResponseToAllChannels(ECR_Ignore);
        Panel->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
        Panel->RegisterComponent();
        Barrier->SetActorLocationAndRotation(Start + Ahead * (Model->GetBoundingBox().Max.X + 150.)
            + Rover->GetActorUpVector() * 170., Rover->GetActorQuat());
        for (int32 Step = 0; Step < 180; ++Step) Rover->Drive(1., 0., false, 1.f/60.f, *Pilot);
        const double Travel = (Rover->GetActorLocation() - Start).Dot(Ahead);
        TestTrue(TEXT("Vehicle approaches and stops at a solid wall"), Travel > 40. && Travel < 170. && Rover->SpeedCmPerSecond() < 25.);
        AddInfo(FString::Printf(TEXT("Travel toward a barrier 1.5 m beyond the nose: %.2f m"), Travel * .01));
        Barrier->Destroy();
        Pilot->ResetDeveloperPosition();
    });
    return true;
}
#endif
