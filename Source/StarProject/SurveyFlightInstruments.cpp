#include "SurveyMode.h"
#include "SurveyAtmosphereModel.h"
#include "SurveyTerrain.h"
#include "SurveyWorld.h"
#include "SurveyOrbitSystem.h"
#include "CanvasItem.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
// Apparent solar noon is the substellar meridian. Longitude is undefined at either pole.
FString LocalSolarTime(FVector Up, FVector Sun)
{
    if (Up.SizeSquared2D() < 1.e-24 || Sun.SizeSquared2D() < 1.e-24) return TEXT("--:--");
    const double Angle = FMath::Atan2(Sun.X * Up.Y - Sun.Y * Up.X, Sun.X * Up.X + Sun.Y * Up.Y);
    const int Minutes = FMath::RoundToInt(720. + 4. * FMath::RadiansToDegrees(Angle)) % 1440;
    return FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60);
}
}

void ASurveyHUD::DrawReadoutFrame(float X,float Y,float Width,float Height)
{
    FCanvasBoxItem Frame(FVector2D(X,Y),FVector2D(Width,Height));
    Frame.SetColor(FLinearColor(.60f,.96f,1.f,.65f));
    Canvas->DrawItem(Frame);
}

void ASurveyHUD::DrawReadoutText(const FString& Value,FLinearColor Ink,float X,float Y)
{
    FCanvasTextItem Text(FVector2D(X,Y),FText::FromString(Value),GEngine->GetMediumFont(),Ink);
    Text.EnableShadow(FLinearColor(0.f,0.f,0.f,.85f));
    Canvas->DrawItem(Text);
}

void ASurveyHUD::DrawAtmosphereInstruments(const ASurveyPawn& Pilot)
{
    const APlayerController* Controller = GetOwningPlayerController();
    if (!Canvas || !Controller || !Controller->IsInputKeyDown(EKeys::V)) return;

    const FVector Position = Pilot.GetActorLocation();
    const auto* Orbit = Pilot.OrbitSystem.Get();
    const FAtlasOrbit* Body = Orbit ? &Orbit->Orbits()[Orbit->NearestPlanet(Position)] : nullptr;
    const int Profile = Body ? Body->Profile : 0;
    const FVector Centre = Pilot.PlanetCenterAt(Position);
    const FVector Offset = Position - Centre;
    const double Radius = Body ? Body->RadiusKm * 1.e5 : SurveyTerrain::MeanRadius;
    const double HeightM = (Offset.Size() - Radius) * .01;
    const FVector Sun = Orbit ? Orbit->StarPosition(Orbit->Seconds()) - Centre : ASurveyStar::InitialPosition();
    const FString Solar = LocalSolarTime(Offset.GetSafeNormal(), Sun.GetSafeNormal());
    const auto Air=Pilot.ExteriorSample(Position);
    const double G=Pilot.IsFlying()?Air.GravityMS2:Pilot.GravityAt(Position).Acceleration*.01;
    const TCHAR* GravityLabel=Pilot.IsFlying()?TEXT("Planet g"):TEXT("Personal g");
    const FLinearColor Ink(.9f, .95f, 1.f), Accent(.38f, .91f, .97f);
    const float Width=FMath::Min(480.f,FMath::Max(1.f,Canvas->ClipX-40.f));
    const float Left=FMath::Max(20.f,Canvas->ClipX-20.f-Width);
    const float Top=Pilot.IsFlying()?18.f:FMath::Clamp(Canvas->ClipY*.15f,90.f,330.f);
    const float X=Left+12.f,Y=Top+7.f;
    DrawReadoutFrame(Left,Top,Width,204.f);
    DrawReadoutText(FString::Printf(TEXT("%s   |   Datum %+.2f km   |   Solar time %s"),
        SurveyAtmosphere::GetPlanet(Profile).Name, HeightM / 1000., *Solar), Accent, X, Y);
    if (Air.PressurePa > 0.)
    {
        DrawReadoutText(FString::Printf(TEXT("Exterior %.3g kPa   |   %.1f K   |   %.4g kg/m3"),
            Air.PressurePa / 1000., Air.TemperatureK, Air.DensityKgM3), Ink, X, Y + 24.f);
        DrawReadoutText(FString::Printf(TEXT("Wind E %+.1f  N %+.1f m/s   |   %s %.2f m/s2"),
            Air.EastWindMS,Air.NorthWindMS,GravityLabel,G),Ink,X,Y+48.f);
    }
    else
    {
        DrawReadoutText(TEXT("Outside model atmosphere   |   Exterior 0 kPa"), Ink, X, Y + 24.f);
        DrawReadoutText(FString::Printf(TEXT("%s %.3g m/s2"),GravityLabel,G),Ink,X,Y+48.f);
    }
    constexpr double CabinSetpointPa = 101325.;
    DrawReadoutText(FString::Printf(TEXT("Cabin setpoint %.1f kPa   |   Delta P %+.2f kPa"),
        CabinSetpointPa / 1000., SurveyAtmosphere::PressureDifferencePa(CabinSetpointPa, Air) / 1000.),
        Ink, X, Y + 72.f);
    // Compare all bodies over the same 10 km path at the displayed datum altitude.
    TActorIterator<ASurveyPlanet> LocalPlanet(Pilot.GetWorld());
    DrawReadoutText(TEXT("Light through 10 km of air at this altitude (550 nm)"), Accent, X, Y + 124.f);
    for (int32 Index = 0; Index < SurveyAtmosphere::PlanetCount; ++Index)
    {
        const auto& Planet = SurveyAtmosphere::GetPlanet(Index);
        const double Dust = Index == 0 && LocalPlanet ? LocalPlanet->DustOpticalDepth : Planet.DustOpticalDepth;
        const auto Optics = SurveyAtmosphere::SampleOptics(Planet, HeightM, Dust);
        if (Index == Profile)
        {
            const double Extinction = Optics.GreenExtinctionPerKm();
            const FString Range = Extinction > 0.
                ? FString::Printf(TEXT("%.3g km"), -FMath::Loge(.02) / Extinction) : TEXT("unbounded");
            DrawReadoutText(FString::Printf(TEXT("550 nm extinction %.3g /km   |   Optical range %s"),
                Extinction, *Range), Ink, X, Y + 96.f);
        }
        DrawReadoutText(FString::Printf(TEXT("%s   %.1f%%"), Planet.Name, 100. * Optics.GreenTransmission(10.)),
            Ink, X + 190.f * (Index % 2), Y + 148.f + 24.f * (Index / 2));
    }
}
