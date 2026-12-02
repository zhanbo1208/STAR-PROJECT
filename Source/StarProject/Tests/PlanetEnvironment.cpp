#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "../PlanetEnvironmentSubsystem.h"
#include "../SurveyEnvironmentSave.h"
#include "../SurveyWorld.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyEnvironmentRuntime, "StarProject.Atmosphere.EnvironmentRuntime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyEnvironmentRuntime::RunTest(const FString&)
{
    auto* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    auto* Environment = World ? World->GetSubsystem<UPlanetEnvironmentSubsystem>() : nullptr;
    if (!TestNotNull(TEXT("Game world owns the simulation"), Environment)) return false;
    TActorIterator<ASurveyStar> Star(World);
    TActorIterator<ASurveyPlanet> Planet(World);
    if (!Star || !Planet) { AddError(TEXT("Missing Meridian scene")); return false; }

    FSurveyEnvironmentSave Original;
    Environment->Capture(Original);
    ON_SCOPE_EXIT { TestTrue(TEXT("Restore original weather"), Environment->Restore(Original)); };
    Environment->ResetEnvironment();
    FSurveyEnvironmentSample Sample;
    TestFalse(TEXT("Stars have no weather profile"), Environment->Sample(ESurveyBodyId::Star, FVector::XAxisVector, Sample));
    TestFalse(TEXT("Centre has no surface direction"), Environment->Sample(ESurveyBodyId::Meridian, FVector::ZeroVector, Sample));
    for (int32 I = 0; I < SurveyAtmosphere::PlanetCount; ++I)
    {
        const auto Body = Environment->BodyAtProfile(I);
        const double RadiusCm = SurveyAtmosphere::GetPlanet(I).RadiusKm * 1.e5;
        if (!TestTrue(TEXT("Samples surface at pole"), Environment->Sample(Body, FVector::ZAxisVector * RadiusCm, Sample))) return false;
        TestTrue(TEXT("Polar sun elevation defined, meridian ambiguous"), Sample.Solar.Valid && !Sample.Solar.LocalTimeDefined);
        TestTrue(TEXT("Local optical range reaches 2 percent contrast"), Sample.VisibilityKm.IsSet() &&
            FMath::IsNearlyEqual(Sample.Optics.GreenTransmission(Sample.VisibilityKm.GetValue()), .02, 1.e-11));
        TestTrue(TEXT("Dust physical column recovers optical depth"), FMath::IsNearlyEqual(
            Sample.AerosolKgM2 * SurveyWeather::DustOpacityM2PerKg, Sample.Weather.DustDepth, 1.e-10));
        TestTrue(TEXT("Above optical and gas cutoff"), Environment->Sample(Body,FVector::XAxisVector*(RadiusCm*10.),Sample) &&
            !Sample.VisibilityKm.IsSet() && Sample.Weather.PressurePa == 0. && Sample.Weather.GravityMS2 > 0.);
    }
    const auto Start = Environment->MeridianCloudForcing();
    Environment->Tick(7.5f);
    const auto Half = Environment->MeridianCloudForcing();
    FSurveyEnvironmentSave MidStep;
    Environment->Capture(MidStep);
    Environment->Tick(7.5f);
    const auto Full = Environment->MeridianCloudForcing();
    TestTrue(TEXT("Stored anchor velocity produces continuous displacement across the fixed step"),
        (Full.DriftKm - 2. * Half.DriftKm + Start.DriftKm).Size() < 1.e-9 && Full.DriftKm.Size() > 0.);
    if (!TestTrue(TEXT("Restore mid-step presentation and weather"), Environment->Restore(MidStep))) return false;
    Environment->Tick(7.5f);
    TestTrue(TEXT("Identical displacement after replay"), Environment->MeridianCloudForcing().DriftKm.Equals(Full.DriftKm, 1.e-12));
    const auto Body = ESurveyBodyId::Meridian;
    const FVector Local = FVector::XAxisVector * SurveyAtmosphere::GetPlanet(0).RadiusKm * 1.e5;
    Environment->Sample(Body, Local, Sample);
    TestEqual(TEXT("Integrated interval"), Sample.WeatherSeconds, 15.);
    TestTrue(TEXT("Stellar light follows sampled direction"),
        FVector::DotProduct(Star->Sunlight->GetForwardVector(), -Planet->GetActorQuat().RotateVector(Sample.SunDirection)) > .999999);
    TestTrue(TEXT("Stellar disk follows sampled direction"),
        FVector::DotProduct(Environment->MeridianLocalCm(Star->GetActorLocation()).GetSafeNormal(), Sample.SunDirection) > .999999);
    const FVector BeforeRebind = Sample.SunDirection;
    Environment->BindMeridianSky(**Star, **Planet);
    Environment->Sample(Body, Local, Sample);
    TestTrue(TEXT("Rebinding a moving star preserves the forcing epoch"), Sample.SunDirection.Equals(BeforeRebind, 1.e-12));
    const auto OriginalDust = Planet->DustOpticalDepth;
    Planet->DustOpticalDepth = 0.f;
    Environment->Sample(Body, Local, Sample);
    TestTrue(TEXT("Authored clear sky removes optical dust without deleting suspended mass"),
        Sample.Optics.DustExtinction == 0. && Sample.AerosolKgM2 > 0.);
    Planet->DustOpticalDepth = OriginalDust;
    const auto Mie = Planet->Atmosphere->MieScatteringScale;
    Environment->Sample(Body, -Local, Sample);
    TestEqual(TEXT("Regional observations preserve global sky configuration"), Planet->Atmosphere->MieScatteringScale, Mie);
    Environment->SetRate(0.);
    Environment->Tick(60.f);
    TestEqual(TEXT("Paused environment keeps exact time"), Environment->Seconds(), 15.);
    FSurveyEnvironmentSave ChangedSun;
    Environment->Capture(ChangedSun);
    ChangedSun.EpochSun = FVector::ZAxisVector;
    ChangedSun.Checksum = ChangedSun.ComputeChecksum();
    if (!TestTrue(TEXT("Restore checkpoint with different stellar geometry"), Environment->Restore(ChangedSun))) return false;
    Environment->Sample(Body, Local, Sample);
    TestTrue(TEXT("Restored disk and sampled sun follow the saved pole-on bearing"),
        Sample.SunDirection.Equals(FVector::ZAxisVector, 1.e-12) &&
        Environment->MeridianLocalCm(Star->GetActorLocation()).GetSafeNormal().Equals(Sample.SunDirection, 1.e-12));
    return true;
}
#endif
