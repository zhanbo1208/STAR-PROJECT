#include "SurveyExplorerQuery.h"
#include "SurveyMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
// Compute once on demand. A long ray does up to 64 optical samples at the
// default panel count, so this query intentionally does not run on every HUD draw.
FAutoConsoleCommandWithWorldAndArgs ObserveTargetCommand(
    TEXT("Star.Environment.ObserveTarget"), TEXT("Read current weather and optical path to the selected Meridian navigation target."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        auto* Environment = World ? World->GetSubsystem<UPlanetEnvironmentSubsystem>() : nullptr;
        const auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
        const auto* Pilot = Controller ? Cast<ASurveyPawn>(Controller->GetPawn()) : nullptr;
        if (!Environment || !Pilot || !Args.IsEmpty())
        {
            UE_LOG(LogTemp, Warning, TEXT("ObserveTarget requires a Meridian pilot and no arguments."));
            return;
        }
        SurveyExplorer::FLegObservation Report;
        if (!ObserveSurveyLeg(*Environment, ESurveyBodyId::Meridian,
            Environment->MeridianLocalCm(Pilot->GetActorLocation()),
            Environment->MeridianLocalCm(Pilot->TargetPosition()), Report))
        {
            UE_LOG(LogTemp, Warning, TEXT("ObserveTarget could not sample this path."));
            return;
        }
        const FString SightLine = Report.SightLine.Status == SurveyAtmosphere::EGreenPathStatus::Integrated
            ? FString::Printf(TEXT("%.4g transmission at 550 nm"), Report.SightLine.Transmission)
            : FString(TEXT("crosses the reference sphere"));
        const FString Wind = Report.HasBearing
            ? FString::Printf(TEXT("tailwind %+.2f m/s, wind toward right %+.2f m/s"), Report.TailwindMS, Report.RightWindMS)
            : FString(TEXT("no horizontal bearing"));
        const FString TargetAir = Report.TargetWeather.PressurePa > 0.
            ? FString::Printf(TEXT("target %.2f K, %.3g Pa"), Report.TargetWeather.AirK, Report.TargetWeather.PressurePa)
            : FString(TEXT("target outside model atmosphere, 0 Pa"));
        UE_LOG(LogTemp, Display, TEXT("ObserveTarget %s at %.0f simulated s: %.3f km chord, %s, %s; %s"),
            *Pilot->TargetLabel(Pilot->Destination), Report.WeatherSeconds, Report.LengthKm, *SightLine, *Wind, *TargetAir);
    }));
}
