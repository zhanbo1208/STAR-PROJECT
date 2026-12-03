#include "SurveyMode.h"
#include "PlanetEnvironmentSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ASurveyHUD::DrawAtmosphereInstruments(const ASurveyPawn& Pilot)
{
    const APlayerController* Controller = GetOwningPlayerController();
    if (!Canvas || !Controller || !Controller->IsInputKeyDown(EKeys::V)) return;

    const auto* Environment = Pilot.GetWorld()->GetSubsystem<UPlanetEnvironmentSubsystem>();
    if (!Environment) return;
    FSurveyEnvironmentSample Local;
    if (!Environment->Sample(ESurveyBodyId::Meridian, Environment->MeridianLocalCm(Pilot.GetActorLocation()), Local)) return;
    const auto& Air = Local.Weather;
    const FLinearColor Ink(.9f, .95f, 1.f), Accent(.38f, .91f, .97f);
    constexpr float X = 32.f, Y = 181.f;
    DrawRect(FLinearColor(.015f, .03f, .05f, .9f), X - 12.f, Y - 7.f,
        FMath::Min(520.f, FMath::Max(1.f, Canvas->ClipX - 40.f)), 216.f);
    const FString SolarTime = Local.Solar.LocalTimeDefined
        ? FString::Printf(TEXT("%.2f h"), Local.Solar.LocalHours) : TEXT("undefined at pole");
    DrawText(FString::Printf(TEXT("MERIDIAN   |   Datum %+.2f km   |   Local solar %s"),
        Local.HeightM / 1000., *SolarTime), Accent, X, Y);
    const FVector Up = Local.LocalCm.GetSafeNormal(), East = SurveyWeather::EastAt(Up);
    if (Air.PressurePa > 0.)
    {
        DrawText(FString::Printf(TEXT("Exterior %.3g kPa   |   %.1f K   |   %.4g kg/m3"),
            Air.PressurePa / 1000., Air.AirK, Air.DensityKgM3), Ink, X, Y + 24.f);
        DrawText(FString::Printf(TEXT("Wind E %+.1f   N %+.1f m/s   |   g %.2f m/s2"),
            Air.Wind.Dot(East), Air.Wind.Dot(FVector::CrossProduct(Up,East)), Air.GravityMS2), Ink, X, Y + 48.f);
    }
    else
    {
        DrawText(TEXT("Outside model atmosphere   |   Exterior 0 kPa"), Ink, X, Y + 24.f);
        DrawText(FString::Printf(TEXT("Local gravity %.3g m/s2"), Air.GravityMS2), Ink, X, Y + 48.f);
    }
    constexpr double CabinSetpointPa = 101325.;
    DrawText(FString::Printf(TEXT("Cabin setpoint %.1f kPa   |   Delta P %+.2f kPa"),
        CabinSetpointPa / 1000., (CabinSetpointPa - Air.PressurePa) / 1000.), Ink, X, Y + 72.f);
    const FString Range = Local.VisibilityKm.IsSet()
        ? FString::Printf(TEXT("%.3g km"), Local.VisibilityKm.GetValue()) : TEXT("unbounded");
    DrawText(FString::Printf(TEXT("550 nm extinction %.3g /km   |   Optical range %s"),
        Local.GreenExtinctionPerKm, *Range), Ink, X, Y + 96.f);
    DrawText(TEXT("10 km transmission at this latitude, longitude and datum height"), Accent, X, Y + 122.f);
    for (int32 I = 0; I < SurveyAtmosphere::PlanetCount; ++I)
    {
        const auto& Profile = SurveyAtmosphere::GetPlanet(I);
        const FVector P = Up * (Profile.RadiusKm * 1.e5 + Local.HeightM * 100.);
        FSurveyEnvironmentSample Comparison;
        const FSurveyEnvironmentSample* Reading = &Local;
        if (I != 0)
        {
            if (!Environment->Sample(Environment->BodyAtProfile(I), P, Comparison)) continue;
            Reading = &Comparison;
        }
        DrawText(FString::Printf(TEXT("%s   %.1f%%"), Profile.Name, 100. * Reading->Optics.GreenTransmission(10.)),
            Ink, X + 190.f * (I % 2), Y + 146.f + 24.f * (I / 2));
    }
}
