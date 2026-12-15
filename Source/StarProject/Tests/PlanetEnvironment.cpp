#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "../SurveyOrbitSystem.h"
#include "../SurveyTerrain.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetEnvironmentTest,"StarProject.Physics.PlanetEnvironment",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FPlanetEnvironmentTest::RunTest(const FString&)
{
    UWorld* World = GEngine->GameViewport->GetWorld();
    TActorIterator<ASurveyOrbitSystem> It(World);
    auto* Player = Cast<ASurveyPawn>(World->GetFirstPlayerController()->GetPawn());
    if (!It || !TestNotNull(TEXT("Survey pawn"), Player)) return false;
    const ASurveyOrbitSystem& Atlas = **It;
    const double T = Atlas.Seconds();
    const double Reference = SurveyAtmosphere::Sample(SurveyAtmosphere::GetPlanet(0), 0.).PressurePa;
    FString Csv = TEXT("body,body_id,orbit,profile,seconds,latitude_deg,datum_m,terrain_m,visible_top_m,gravity_ms2,density,pressure_pa,temp_k,wind_e,wind_n,old_pilot_ms,old_coast_ms,limit_ms,personal_g\n");
    int Matrix = 0, Cases = 0, LegacyMismatch = 0;
    for (int I = 0; I < Atlas.Orbits().Num(); ++I)
    {
        const auto& Orbit = Atlas.Orbits()[I];
        if (Orbit.Kind != EAtlasBody::Planet) continue;
        const auto& Planet = SurveyAtmosphere::GetPlanet(Orbit.Profile);
        const FVector Centre = Atlas.Position(I, T);
        const FVector Motion = (Atlas.Position(I, T + .5) - Atlas.Position(I,T - .5));
        TestTrue(TEXT("Analytic centre velocity agrees with a central difference"),
            Motion.Equals(Atlas.PlanetFrame(I,T).OriginVelocityCmPerSecond, .05));
        const double Visible = SurveyAtmosphere::SampleOptics(Planet, 0., 0.).TopKm()*1000.;
        auto Check = [&](double Latitude, double Altitude)
        {
            const FVector Up = FRotator(Latitude, 71., 0.).Vector();
            const FVector P = Centre + Up * ((Orbit.RadiusKm * 1000. + Altitude) * 100.);
            const auto E = Player->EnvironmentAt(P, true);
            const auto A = Player->ExteriorSample(P);
            const auto G = Player->GravityAt(P);
            const auto Expected = SurveyAtmosphere::Sample(Planet, Altitude, FMath::DegreesToRadians(Latitude));
            const double Cap = 1000. - 710. * FMath::Clamp(Expected.PressurePa/Reference, 0., 1.);
            TestTrue(TEXT("Profile, body and orbital row are resolved independently"), E.Body != ESurveyBodyId::Unknown &&
                Orbit.Id.Equals(Planet.Name, ESearchCase::IgnoreCase) && E.OrbitIndex == I && E.ProfileIndex == Orbit.Profile);
            TestEqual(TEXT("Signed geodetic height"), E.DatumM, Altitude, .0001);
            TestEqual(TEXT("Pressure at actual latitude"), A.PressurePa, Expected.PressurePa, .0003);
            TestEqual(TEXT("Pressure-limited cruise"), E.CruiseLimitMS(), Cap, .0001);
            TestTrue(TEXT("Wind is tangent and has the magnitude of the local components"),
                FMath::Abs(E.WindMS.Dot(E.Up)) < 1.e-7 &&
                FMath::IsNearlyEqual(E.WindMS.Size(), FVector2D(A.EastWindMS,A.NorthWindMS).Size(), 1.e-6));
            TestTrue(TEXT("Radial attraction remains above the EVA boundary"),
                E.GravityMS2.Equals(-Up*SurveyAtmosphere::GravityAtAltitude(Planet,Altitude), 1.e-6));
            TestTrue(TEXT("The visible top controls EVA, independent of the gas column"), Altitude < Visible ?
                G.Zone == ESurveyGravity::Planet && FMath::Abs(G.Acceleration*.01 - Expected.GravityMS2)<1.e-6 :
                G.Zone == ESurveyGravity::Space && G.Acceleration == 0.);
            const double Terrain = E.TerrainClearanceM.GetValue();
            const double Old = ASurveyPawn::CruiseLimitMS(FMath::Max(0.,Altitude));
            const double OldCoast = ASurveyPawn::CruiseLimitMS(FMath::Max(0.,Terrain));
            if (FMath::Abs(Old-Cap)>.01 || FMath::Abs(OldCoast-Cap)>.01) ++LegacyMismatch;
            Csv += FString::Printf(TEXT("%s,%d,%d,%d,%.9f,%.4f,%.6f,%.6f,%.6f,%.9f,%.12g,%.12g,%.9f,%.9f,%.9f,%.6f,%.6f,%.6f,%.9f\n"),
                *Orbit.Id,int(E.Body),I,Orbit.Profile,T,Latitude,E.DatumM,Terrain,Visible,A.GravityMS2,A.DensityKgM3,
                A.PressurePa,A.TemperatureK,A.EastWindMS,A.NorthWindMS,Old,OldCoast,E.CruiseLimitMS(),G.Acceleration*.01);
            ++Cases;
        };
        for (double Lat : {0.,45.,-45.})
        {
            for (double Height : {0.,10000.,45000.,300000.}) { Check(Lat,Height); ++Matrix; }
            const double H = SurveyAtmosphere::Sample(Planet,0.,FMath::DegreesToRadians(Lat)).ScaleHeightM;
            const double Cutoff = 20.*H / (1. - 20.*H/(1000.*Planet.RadiusKm));
            for (double Extra : {-100., Visible-.5, Visible+.5, Cutoff-.5, Cutoff+.5}) Check(Lat,Extra);
        }
        Check(90.,10000.);
        Check(-90.,10000.);
        const auto CentreSample = Player->EnvironmentAt(Centre);
        TestTrue(TEXT("Undefined radial direction has no singular impulse"), CentreSample.GravityMS2.IsZero() &&
            !CentreSample.Up.ContainsNaN() && !CentreSample.WindMS.ContainsNaN());
    }
    const auto First = Player->EnvironmentAt(FRotator(5,19,0).Vector()*(SurveyTerrain::MeanRadius+1.e6),true);
    const auto Other = Player->EnvironmentAt(FRotator(5,175,0).Vector()*(SurveyTerrain::MeanRadius+1.e6),true);
    TestTrue(TEXT("Terrain height alone does not change the limiter"),
        FMath::Abs(First.TerrainClearanceM.GetValue()-Other.TerrainClearanceM.GetValue())>1. &&
        FMath::Abs(First.CruiseLimitMS()-Other.CruiseLimitMS())<1.e-6);
    TestTrue(TEXT("Invalid orbit cannot access a missing profile"), Atlas.HeightCm({},INDEX_NONE)==0. &&
        Atlas.PlanetFrame(INDEX_NONE,T).OriginCm.IsZero());
    TestEqual(TEXT("Four planets x four datum heights x three latitudes"), Matrix, 48);
    TestTrue(TEXT("Former Meridian-only lookup failed on other planets"), LegacyMismatch > 0);
    AddInfo(FString::Printf(TEXT("%d environmental samples, %d old limiter discrepancies >0.01 m/s"),Cases,LegacyMismatch));
    FString Output;
    if (FParse::Value(FCommandLine::Get(),TEXT("PhysicsOutput="),Output))
        TestTrue(TEXT("Environment evidence"),FFileHelper::SaveStringToFile(Csv,*(Output/TEXT("planets.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    return true;
}
#endif
