#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "../SurveyTitleScene.h"
#include "../SurveyTitle.h"
#include "../SurveyFieldMap.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "UnrealClient.h"

// Optional 36 s reel. Run with -TitleEvidence -TitleFilm -benchmark -fps=24.
class FTitleReel final : public IAutomationLatentCommand
{
    TSharedPtr<FSurveyTitleScene> Scene;
    int Frame = 0;
public:
    explicit FTitleReel(TSharedPtr<FSurveyTitleScene> In) : Scene(In) {}
    virtual bool Update() override
    {
        if (FScreenshotRequest::IsScreenshotRequested()) return false;
        if (Frame >= 48 * FSurveyTitleScene::Shot) return true;
        Scene->Seconds = Frame / 24.;
        Scene->Update();
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("TitleFilm%04d.png"), Frame++), true, false);
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurveyTitleTest, "StarProject.UI.TitleScreen",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSurveyTitleTest::RunTest(const FString&)
{
    UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    auto* PC = World ? World->GetFirstPlayerController() : nullptr;
    auto* Pilot = PC ? Cast<ASurveyPawn>(PC->GetPawn()) : nullptr;
    if (!TestNotNull(TEXT("Survey pilot"), Pilot)) return false;
    if (!Pilot->Title) Pilot->OpenTitle();
    auto Scene = Pilot->Title;
    if (!TestTrue(TEXT("Opens before gameplay"), Scene.IsValid())) return false;
    TestTrue(TEXT("Two separate traffic actors"), Scene->Inbound.Hull.IsValid() && Scene->Outbound.Hull.IsValid()
        && Scene->Inbound.Hull != Scene->Outbound.Hull);
    TestTrue(TEXT("Never save the title screen"), !Pilot->WriteCheckpoint());
    TestFalse(TEXT("Arrival timer does not start on the title screen"), FSurveyFieldMap::Visible(*Pilot));
    auto Menu = Scene->Menu;
    TestTrue(TEXT("Orrery material loaded"), Menu->Sky.IsValid());
    USurveyJournal* Older = nullptr;
    auto* Latest = Pilot->FindCheckpoint(Older);
    TestEqual(TEXT("Continue only with a valid journal"), Menu->bContinue, Latest != nullptr);
    auto Key = [Menu](FKey K)
    {
        Menu->OnKeyDown(Menu->GetCachedGeometry(), FKeyEvent(K, FModifierKeysState(), 0, false, 0, 0));
    };
    auto Click = [Menu](FVector2f P)
    {
        const auto Geometry = FGeometry::MakeRoot(FVector2f(1600,900), FSlateLayoutTransform());
        const TSet<FKey> MouseButtons;
        const FPointerEvent Event(0, P, P, MouseButtons, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
        Menu->OnMouseButtonDown(Geometry, Event);
        Menu->OnMouseButtonUp(Geometry, Event);
    };
    Click({220,600});
    TestTrue(TEXT("Click opens graphics"), Menu->bSettings);
    const bool VSync = UGameUserSettings::GetGameUserSettings()->IsVSyncEnabled();
    Key(EKeys::Down);
    Key(EKeys::Down);
    Key(EKeys::Right);
    TestEqual(TEXT("Settings preview"), Menu->bVSync, !VSync);
    Key(EKeys::Escape);
    TestFalse(TEXT("Escape closes graphics"), Menu->bSettings);
    TestEqual(TEXT("Cancel keeps settings"), UGameUserSettings::GetGameUserSettings()->IsVSyncEnabled(), VSync);
    // Test persistence only in an isolated profile, never in a developer's own settings.
    FString SettingsDirectory;
    if (FParse::Param(FCommandLine::Get(), TEXT("TitleSettingsTest")) &&
        Pilot->Profile.StartsWith(TEXT("SurveyTest_")) && FParse::Value(FCommandLine::Get(),TEXT("UserDir="), SettingsDirectory))
    {
        auto* Settings = UGameUserSettings::GetGameUserSettings();
        if (!Latest)
        {
            Click({240,600});
            Click({485,539});
            Click({190,690});
            TestFalse(TEXT("Apply returns to menu"), Menu->bSettings);
            TestEqual(TEXT("Apply vertical sync"), Settings->IsVSyncEnabled(), !VSync);
        }
        bool SavedVSync = false;
        TestTrue(TEXT("Saved graphics preference"), GConfig->GetBool(TEXT("/Script/Engine.GameUserSettings"),
            TEXT("bUseVSync"), SavedVSync, GGameUserSettingsIni));
        TestEqual(TEXT("Saved vertical sync matches runtime"), SavedVSync, Settings->IsVSyncEnabled());
    }
    Key(EKeys::Up);
    Scene->Seconds = 0.;
    TestEqual(TEXT("Starts in orbit"), Scene->Blend(), 0.);
    Scene->Advance(17.25f);
    TestTrue(TEXT("Crossfade"), FMath::IsNearlyEqual(Scene->Blend(), .5));
    Scene->Advance(1.f);
    TestEqual(TEXT("Orrery covers camera reset"), Scene->Blend(), 1.);
    Scene->Advance(18.f);
    TestTrue(TEXT("Back to Meridian"), Scene->Seconds < 1. && Scene->Blend() == 0.);
    if (FParse::Param(FCommandLine::Get(), TEXT("TitleEvidence")))
    {
        auto After = [](float Delay, TFunction<void()> Action)
        {
            FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Action), Delay));
        };
        Scene->bHold = true;
        auto Shot = [=](double T, const TCHAR* Name)
        {
            After(.05f, [=]{ Scene->Seconds = T; Scene->Update(); });
            After(1.f, [=]{ FScreenshotRequest::RequestScreenshot(Name, true, false); });
            After(.35f, []{});
        };
        TestTrue(TEXT("No gameplay on startup"), Pilot->bFirstTick);
        const int64 Generation = Latest ? Latest->Generation : 0;
        if (FParse::Param(FCommandLine::Get(), TEXT("TitleFilm")))
        {
            FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FTitleReel>(Scene));
        }
        else
        {
            Shot(.4, Latest ? TEXT("Title-Continue.png") : TEXT("Title-Station.png"));
            if (!Latest)
            {
                Shot(5., TEXT("Title-Approach.png"));
                Shot(10., TEXT("Title-Wheel.png"));
                Shot(16., TEXT("Title-Departure.png"));
                Shot(17.25, TEXT("Title-Dissolve.png"));
                Shot(23., TEXT("Title-System.png"));
                Shot(30., TEXT("Title-Orbits.png"));
                After(.05f, [=]{ Click({240,600}); });
                Shot(4., TEXT("Title-Settings.png"));
                After(.05f, [=]{ Key(EKeys::Escape); Key(EKeys::Up); });
            }
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("TitleQuit")))
        {
            After(.25f, [=]{ Click({240,695}); });
            After(4.f, [this]{ AddError(TEXT("Exit did not close the game")); });
            return true;
        }
        After(.2f, [=]{ if (Generation) Key(EKeys::Enter); else Click({240,520}); });
        After(.9f, [=,this]
        {
            TestTrue(TEXT("Start returns control to the pilot"), !Pilot->Title && !Pilot->bFirstTick && !PC->bShowMouseCursor);
            TestFalse(TEXT("Shuttles removed"), Scene->Inbound.Hull.IsValid() || Scene->Outbound.Hull.IsValid());
            TestEqual(TEXT("Restored the latest valid generation"), Pilot->SaveGeneration, Generation);
            if (Pilot->Profile.StartsWith(TEXT("SurveyTest_")) && Generation == 0)
                TestTrue(TEXT("Write test journal after launch"), Pilot->WriteCheckpoint());
            FScreenshotRequest::RequestScreenshot(TEXT("Title-Playing.png"), true, false);
        });
        After(.4f, []{});
    }
    else
    {
        Key(EKeys::Enter);
        TestTrue(TEXT("Menu dismissed"), !Pilot->Title && !PC->bShowMouseCursor);
        if (Pilot->Title) Pilot->CloseTitle();
    }
    return true;
}
#endif
