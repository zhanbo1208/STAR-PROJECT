#include "SurveyMode.h"
#include "SurveyAtmosphereModel.h"
#include "SurveyTerrain.h"
#include "SurveyWorld.h"
#include "SurveyOrbitSystem.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ASurveyHUD::DrawAtmosphereInstruments(const ASurveyPawn& Pilot)
{
    const APlayerController* Controller = GetOwningPlayerController();
    if (!Canvas || !Controller || !Controller->IsInputKeyDown(EKeys::V)) return;

    const FVector Position = Pilot.GetActorLocation();
    const int I=Pilot.OrbitSystem?Pilot.OrbitSystem->NearestPlanet(Position):INDEX_NONE;
    const double Radius=Pilot.OrbitSystem?Pilot.OrbitSystem->Orbits()[I].RadiusKm*1.e5:SurveyTerrain::MeanRadius;
    const double HeightM=((Position-Pilot.PlanetCenterAt(Position)).Size()-Radius)*.01;
    const auto Air=Pilot.ExteriorSample(Position);
    const FLinearColor Ink(.9f, .95f, 1.f), Accent(.38f, .91f, .97f);
    constexpr float X = 32.f, Y = 181.f;
    DrawRect(FLinearColor(.015f, .03f, .05f, .9f), X - 12.f, Y - 7.f,
        FMath::Min(480.f, FMath::Max(1.f, Canvas->ClipX - 40.f)), 205.f);
    DrawText(FString::Printf(TEXT("ATMOSPHERE   |   Datum altitude %+.2f km"), HeightM / 1000.), Accent, X, Y);
    if (Air.PressurePa > 0.)
    {
        DrawText(FString::Printf(TEXT("Exterior %.3g kPa   |   %.1f K   |   %.4g kg/m3"),
            Air.PressurePa / 1000., Air.TemperatureK, Air.DensityKgM3), Ink, X, Y + 24.f);
        DrawText(FString::Printf(TEXT("Mean wind   E %+.1f   N %+.1f m/s   |   g %.2f m/s2"),
            Air.EastWindMS, Air.NorthWindMS, Air.GravityMS2), Ink, X, Y + 48.f);
    }
    else
    {
        DrawText(TEXT("Outside model atmosphere   |   Exterior 0 kPa"), Ink, X, Y + 24.f);
        DrawText(FString::Printf(TEXT("Local gravity %.3g m/s2"), Air.GravityMS2), Ink, X, Y + 48.f);
    }
    constexpr double CabinSetpointPa = 101325.;
    DrawText(FString::Printf(TEXT("At %.1f kPa cabin setpoint   |   Delta P %+.2f kPa"),
        CabinSetpointPa / 1000., SurveyAtmosphere::PressureDifferencePa(CabinSetpointPa, Air) / 1000.),
        Ink, X, Y + 72.f);
    // Compare all bodies over the same 10 km path at the displayed datum altitude.
    TActorIterator<ASurveyPlanet> LocalPlanet(Pilot.GetWorld());
    DrawText(TEXT("Light through 10 km of air at this altitude (550 nm)"), Accent, X, Y + 100.f);
    for (int32 Index = 0; Index < SurveyAtmosphere::PlanetCount; ++Index)
    {
        const auto& Body = SurveyAtmosphere::GetPlanet(Index);
        const double Dust = Index == 0 && LocalPlanet ? LocalPlanet->DustOpticalDepth : Body.DustOpticalDepth;
        const auto Optics = SurveyAtmosphere::SampleOptics(Body, HeightM, Dust);
        DrawText(FString::Printf(TEXT("%s   %.1f%%"), Body.Name, 100. * Optics.GreenTransmission(10.)),
            Ink, X + 190.f * (Index % 2), Y + 124.f + 24.f * (Index / 2));
    }
}
