#include "SurveyTitleScene.h"
#include "SurveyMode.h"
#include "SurveyOrbitalStation.h"
#include "SurveyVessel.h"
#include "MeridianStationMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "SurveyTitle.h"

void FSurveyTitleScene::FShuttle::Spawn(UWorld& World)
{
    FActorSpawnParameters Parameters;
    Parameters.ObjectFlags |= RF_Transient;
    AActor* Ship = World.SpawnActor<AActor>(Parameters);
    if (!Ship) return;
    Hull = Ship;
    auto* Body = NewObject<USceneComponent>(Ship);
    Ship->SetRootComponent(Body);
    Body->RegisterComponent();
    Ship->SetActorEnableCollision(false);
    TArray<TObjectPtr<UProceduralMeshComponent>> Steps;
    TArray<TObjectPtr<UStaticMeshComponent>> Wings;
    TObjectPtr<UProceduralMeshComponent> Door, Armour;
    SurveyVessel::Build(*Ship, Steps, Door, Armour, Wings, Skids, Braces);
    for (auto& Step : Steps) Step->SetVisibility(false);
    SurveyVessel::SetLandingGearPose(Skids, Braces, 1.);
    for (int I = 0; I < Wings.Num(); ++I)
        Wings[I]->SetRelativeTransform(SurveyVessel::WingPose(I, 1.));
    auto* Rim = NewObject<UPointLightComponent>(Ship);
    Rim->SetupAttachment(Body);
    Rim->SetRelativeLocation(FVector(450., 920., 780.));
    Rim->SetIntensityUnits(ELightUnits::Lumens);
    Rim->SetIntensity(95000.f);
    Rim->SetLightColor(FLinearColor(.37f, .72f, 1.f));
    Rim->SetAttenuationRadius(2350.f);
    Rim->SetCastShadows(false);
    Rim->RegisterComponent();
}

double FSurveyTitleScene::Blend() const
{
    if (!Station.IsValid()) return 1.;
    return FMath::SmoothStep(Shot - Dissolve, Shot, Seconds)
        * (1. - FMath::SmoothStep(2. * Shot - Dissolve, 2. * Shot, Seconds));
}

void FSurveyTitleScene::Advance(float Delta)
{
#if WITH_DEV_AUTOMATION_TESTS
    if (bHold) return;
#endif
    Seconds = FMath::Fmod(Seconds + Delta, Shot * 2.);
    Update();
}

void FSurveyTitleScene::Update()
{
    if (!Station.IsValid()) return;
    const FTransform Frame = Station->GetActorTransform();
    const double T = Seconds > Shot * 1.5 ? Seconds - Shot * 2. : Seconds;
    const double Phase = FMath::Clamp(T / Shot, -.10, 1.);
    const double Angle = .98 - .32 * Phase;
    const FVector Eye = FVector(FMath::Cos(Angle), FMath::Sin(Angle), .47 - Phase * .07) * (7950. - 840. * Phase);
    const FRotator Look = (-Eye).Rotation() + FRotator(-.8, -12., -10. + Phase * 4.);
    const FQuat Basis = Look.Quaternion();
    View.Location = Frame.TransformPosition(Eye * 100.);
    View.Rotation = (Frame.GetRotation() * Basis).Rotator();
    View.FOV = 61.f;
    View.bConstrainAspectRatio = false;

    // Approach from outside the wheel, then flare over the open side of the deck.
    // A long dolly across the foreground makes the parallax of both passes legible.
    auto Fly = [&](FShuttle& Traffic, bool Arriving)
    {
        if (!Traffic.Hull.IsValid()) return;
        const double U = FMath::Clamp((Arriving ? T : Shot - T) / 14., 0., 1.);
        const double Side = Arriving ? -1. : 1.;
        const FVector Pad(MeridianStation::PadCenterX + Side * 18., MeridianStation::PadCenterY,
            MeridianStation::DeckZ + 2.2);
        const FVector Gate = Pad + FVector(0., 140., 60.);
        const double Depth = 53. + 95. * U + 160. * U * U;
        const double Across = Arriving ? -.095 + U * .41 : .48 - U * .33;
        const double High = Arriving ? -.133 - U * .045 : .14 - U * .055;
        const FVector Near = Eye + Basis.RotateVector(FVector(1., Across, High) * Depth);
        const double Route = FMath::SmoothStep(.29, .84, U);
        const double Flare = FMath::SmoothStep(.805, 1., U);
        const FVector Approach = FMath::Lerp(Near, Gate, Route) + FVector(90., 800., 280.) * (Route * (1. - Route));
        const FVector Position = FMath::Lerp(Approach, Pad, Flare);
        const FVector Direction = FMath::Lerp((Gate - Near).GetSafeNormal(), -FVector::YAxisVector, Route) * (Arriving ? 1. : -1.);
        const FQuat Attitude = FRotationMatrix::MakeFromXZ(Direction, FVector::UpVector).ToQuat()
            * FRotator(0., Side * (1. - Route) * 17., Side * (1. - Route) * -18.).Quaternion();
        SurveyVessel::SetLandingGearPose(Traffic.Skids, Traffic.Braces, 1. - FMath::SmoothStep(.74, .9, U));
        Traffic.Hull->SetActorLocationAndRotation(Frame.TransformPosition(Position * 100.), Frame.GetRotation() * Attitude);
    };
    Fly(Inbound, true);
    Fly(Outbound, false);
}

void ASurveyPawn::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    if (Title && Title->Station.IsValid()) OutResult = Title->View;
    else Super::CalcCamera(DeltaTime, OutResult);
}

void ASurveyPawn::OpenTitle()
{
    bTitlePending = false;
    auto* PC = Cast<APlayerController>(GetController());
    auto* Viewport = GetWorld()->GetGameViewport();
    if (!PC || !Viewport || Title) return;
    Title = MakeShared<FSurveyTitleScene>();
    Title->Station = OrbitalStation;
    if (OrbitalStation)
    {
        Title->Inbound.Spawn(*GetWorld());
        Title->Outbound.Spawn(*GetWorld());
        Title->Update();
    }
    USurveyJournal* Older = nullptr;
    Title->Menu = SNew(SSurveyTitle).Scene(Title).Controller(PC).CanContinue(FindCheckpoint(Older) != nullptr)
        .OnStart(FSimpleDelegate::CreateUObject(this, &ASurveyPawn::CloseTitle));
    Viewport->AddViewportWidgetContent(Title->Menu.ToSharedRef(), 100);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Title->Menu);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Mode);
    PC->bShowMouseCursor = true;
}

void ASurveyPawn::CloseTitle()
{
    if (!Title) return;
    if (auto* Viewport = GetWorld()->GetGameViewport())
        Viewport->RemoveViewportWidgetContent(Title->Menu.ToSharedRef());
    if (Title->Inbound.Hull.IsValid()) Title->Inbound.Hull->Destroy();
    if (Title->Outbound.Hull.IsValid()) Title->Outbound.Hull->Destroy();
    Title.Reset();
    NextSave = GetWorld()->GetTimeSeconds() + 30.;
    if (auto* PC = Cast<APlayerController>(GetController()))
    {
        PC->FlushPressedKeys();
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    }
}
