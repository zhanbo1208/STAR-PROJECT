#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyCircularEphemeris.h"
#include "../SurveyExplorerQuery.h"
#include "../SurveyRegionalQuery.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Math/RotationMatrix.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyExplorerFrame, "StarProject.Atmosphere.ExplorerFrame",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyExplorerFrame::RunTest(const FString&)
{
    const SurveyEphemeris::FCircularOrbit Orbit{1.5e8, 300. * 86400., 19. * 3600., 23., 17., 33., 82.};
    SurveyEphemeris::FFrame Current, Next, Previous;
    constexpr double T = 12345., Dt = .5;
    if (!SurveyEphemeris::Evaluate(Orbit, T, Current) || !SurveyEphemeris::Evaluate(Orbit, T + Dt, Next)
        || !SurveyEphemeris::Evaluate(Orbit, T - Dt, Previous)) return false;
    constexpr double CmPerKm = 1.e5;
    FSurveyBodyFrame Native;
    Native.OriginCm = Current.CenterKm * CmPerKm;
    Native.OriginVelocityCmPerSecond = Current.CenterVelocityKmS * CmPerKm;
    Native.LocalToSystemRotation = FRotationMatrix::MakeFromXY(Current.X, Current.Y).ToQuat();
    Native.AngularVelocityRadPerSecond = Current.AngularVelocityRadS;
    const FVector LocalKm(900., 60., 1110.);
    const FSurveyFlightState Local{LocalKm * CmPerKm, FVector::ZeroVector};
    const auto System = Native.ToSystem(Local);
    TestTrue(TEXT("Ephemeris and native position agree to 0.01 cm"),
        FVector::Dist(System.PositionCm, (Current.CenterKm + Current.ToInertialVector(LocalKm)) * CmPerKm) < .01);
    const FVector Rate = ((Next.CenterKm - Previous.CenterKm) +
        (Next.ToInertialVector(LocalKm) - Previous.ToInertialVector(LocalKm))) * (CmPerKm / (2. * Dt));
    TestTrue(TEXT("Co-moving native velocity agrees to 0.02 cm/s with central difference"),
        FVector::Dist(System.VelocityCmPerSecond, Rate) < .02);
    const auto Returned = Native.ToLocal(System);
    TestTrue(TEXT("Surface position and velocity round-trip"), FVector::Dist(Returned.PositionCm, Local.PositionCm) < .02
        && Returned.VelocityCmPerSecond.Size() < 1.e-4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyExplorerLeg, "StarProject.Atmosphere.ExplorerLeg",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyExplorerLeg::RunTest(const FString&)
{
    auto* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    auto* Env = World ? World->GetSubsystem<UPlanetEnvironmentSubsystem>() : nullptr;
    if (!TestNotNull(TEXT("Environment in game world"), Env)) return false;
    for (int32 I = 0; I < SurveyAtmosphere::PlanetCount; ++I)
    {
        const auto Body = Env->BodyAtProfile(I);
        const FVector A = FVector::XAxisVector * (SurveyAtmosphere::GetPlanet(I).RadiusKm * 1.e5);
        const FVector B = A + FVector::YAxisVector * 1.e6;
        SurveyExplorer::FLegObservation Leg;
        if (!TestTrue(TEXT("Site to elevated target"), ObserveSurveyLeg(*Env, Body, A, B, Leg))) return false;
        TestTrue(TEXT("East heading and optical range"), Leg.HasBearing && Leg.LengthKm == 10.
            && FMath::IsNearlyEqual(Leg.TailwindMS, Leg.ObserverWeather.Wind.Y, 1.e-10)
            && Leg.SightLine.Status == SurveyAtmosphere::EGreenPathStatus::Integrated);
        TestTrue(TEXT("Radial sight line has no surface bearing"), ObserveSurveyLeg(*Env, Body, A, A * 1.01, Leg)
            && !Leg.HasBearing);
        TestTrue(TEXT("Underground chord is identified"), ObserveSurveyLeg(*Env, Body, A, -A, Leg)
            && Leg.SightLine.Status == SurveyAtmosphere::EGreenPathStatus::BelowDatum);
        FSurveyRegionalForcing Patch;
        if (!TestTrue(TEXT("Polar forcing tile samples the same body"), SampleRegionalForcing(*Env, Body,
            FVector::ZAxisVector, FVector::YAxisVector, 5000., 3., Patch))) return false;
        SurveyRegional::FSample Node;
        FSurveyEnvironmentSample Point;
        const FVector Centre = FVector::ZAxisVector * (A.Size() + 500000.);
        if (!TestTrue(TEXT("Tile centre available"), Patch.Tile.Read(FVector::ZAxisVector, Node)
            && Env->Sample(Body, Centre, Point))) return false;
        TestTrue(TEXT("Node matches direct physical sampling"), Patch.Body == Body && Patch.HeightM == 5000.
            && Patch.Tile.WeatherSeconds == Point.WeatherSeconds
            && FMath::IsNearlyEqual(Node.HazeExcessPerM, Point.RegionalHazeExcessPerM, 1.e-15)
            && FMath::IsNearlyEqual(Node.AirK, Point.Weather.AirK, 1.e-10));
        TestFalse(TEXT("Unknown target body"), ObserveSurveyLeg(*Env, ESurveyBodyId::Unknown, A, B, Leg));
    }
    return true;
}
#endif
