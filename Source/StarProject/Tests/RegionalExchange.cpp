#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyRegionalExchange.h"
#include "../SurveyWeather.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRegionalExchangeTest,
    "StarProject.Atmosphere.RegionalFaceExchange",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FRegionalExchangeTest::RunTest(const FString&)
{
    using namespace SurveyRegionalExchange;
    // Two sites draw from one stock, with one additional outlet on a second parent.
    FCell Cells[]={{.75,4.,0.},{0.,2.,0.}};
    FFace Faces[]={{10,0,0,2.},{10,1,1,0.},{20,0,0,4.}};
    FCellScratch Scratch[2]{};
    FCellResult Result[2]{};
    double Grants[3]{};
    if (!TestTrue(TEXT("Reserve all three faces"),Reserve(Cells,Faces,Scratch,Grants))) return false;
    TestEqual(TEXT("First site reserves one kg"),Grants[0],1.);
    TestEqual(TEXT("Second site reserves two kg"),Grants[2],2.);
    FFlux Actual[]={{Grants[0],0.},{0.,.5},{Grants[2],0.}};
    if (!TestTrue(TEXT("Commit both parent updates"),Book(Cells,Faces,Grants,Actual,Scratch,Result))) return false;
    TestEqual(TEXT("Donor exhausted"),Result[0].ColumnKgM2,0.);
    TestEqual(TEXT("Outlet mass divided by its receiving area"),Result[1].ColumnKgM2,.25);
    Actual[2].ImportedKg=2.25;
    TestFalse(TEXT("Reject overdraw"),Book(Cells,Faces,Grants,Actual,Scratch,Result));
    TestEqual(TEXT("Failed exchange preserves staged result"),Result[1].ColumnKgM2,.25);

    using SurveyWeather::FGlobe;
    FGlobe Globe;
    Globe.Initialize(1,6);
    const int32 A=Globe.ContainingCell(FVector::XAxisVector);
    const int32 B=Globe.ContainingCell(FVector::ZAxisVector);
    if (!TestTrue(TEXT("Distinct Ferrum face owners"),A>=0 && B>=0 && A!=B)) return false;
    const double Area=Globe.AreaM2();
    FCell Physical[]={{Globe.Column(A).AirDust,Area,0.},{Globe.Column(B).AirDust,Area,0.}};
    const double Demand=Physical[0].ColumnKgM2*Area/1024.;
    FFace PhysicalFaces[]={{0,0,0,Demand},{0,1,1,0.}};
    double Grant[2]{};
    if (!TestTrue(TEXT("Reserve using the real spherical donor"),Reserve(Physical,PhysicalFaces,Scratch,Grant))) return false;
    const FFlux Boundary[]={{Grant[0],0.},{0.,Grant[0]}};
    if (!TestTrue(TEXT("Credit the receiving control volume"),Book(Physical,PhysicalFaces,Grant,Boundary,Scratch,Result))) return false;
    TArray<double> State;
    Globe.Pack(State);
    State[A*FGlobe::ValuesPerColumn+7]=Result[0].ColumnKgM2;
    State[B*FGlobe::ValuesPerColumn+7]=Result[1].ColumnKgM2;
    if (!TestTrue(TEXT("Packed Ferrum state accepts the exchange"),FGlobe::ValidData(State,6))) return false;
    Globe.Unpack(State);
    Globe.Step(15.,SurveyWeather::SunAt(1,7.5,FVector::XAxisVector));
    State.Reset();
    Globe.Pack(State);
    return TestTrue(TEXT("Climate step after local exchange remains valid"),FGlobe::ValidData(State,6));
}
#endif
