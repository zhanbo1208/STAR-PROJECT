#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyFreight.h"
#include "../MeridianCommsArray.h"
#include "../SurveyTerrain.h"
#include "Engine/GameViewportClient.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuantumRoutesTest,"StarProject.Flight.EveryQuantumRoute",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FQuantumRoutesTest::RunTest(const FString&)
{
    UWorld* W=GEngine->GameViewport->GetWorld();
    auto* PC=W->GetFirstPlayerController();
    auto* P=Cast<ASurveyPawn>(PC->GetPawn());
    if(!TestNotNull(TEXT("Survey pilot"),P) || !TestNotNull(TEXT("Freight directory"),P->Freight.Get()))return false;
    FString Dir;
    if(!FParse::Value(FCommandLine::Get(),TEXT("FreightEvidence="),Dir))Dir=FPaths::ProjectSavedDir()/TEXT("FreightSurvey");
    IFileManager::Get().MakeDirectory(*Dir,true);
    const FString File=Dir/TEXT("quantum-routes.csv");
    const auto Encoding=FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM;
    if(!TestTrue(TEXT("Create route ledger"),FFileHelper::SaveStringToFile(
        TEXT("from,to,start_range_km,flight_seconds,min_sampled_agl_km,release_km,cycle_steps,result\n"),*File,Encoding)))return false;
    const auto SavedMarks=P->Marks;
    const int SavedDestination=P->Destination;
    P->ResetDeveloperPosition();FSurveyFlightFixture::AtSeat(P);
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Pressed,1.f));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>([=,this]{
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Released,0.f));
        TestTrue(TEXT("Boarded at the pilot seat"),P->IsFlying());
    },.2f));
    struct FTotals {int Next=0,Passed=0,Failed=0;};
    const auto Totals=MakeShared<FTotals>();
    const auto Local=P->QuantumBeacons.FilterByPredicate([](const auto& B){return !B.Source.StartsWith(TEXT("Planet/"));});
    const int N=Local.Num();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([=,this]{
        FString Rows;
        const double BatchStart=FPlatformTime::Seconds();
        while(Totals->Next<N*N && FPlatformTime::Seconds()-BatchStart<.18)
        {
            const int Flat=Totals->Next++,From=Flat/N,To=Flat%N;
            if(From==To)continue;
            const auto& A=Local[From];const auto& B=Local[To];
            const FVector Fix=P->BeaconPosition(B.Id),Origin=P->BeaconPosition(A.Id);
            const FVector Eye=Origin+Origin.GetSafeNormal()*40.e5;
            const FQuat Aim=FRotationMatrix::MakeFromX(Fix-Eye).ToQuat();
            const FVector Start=Eye-Aim.RotateVector(SurveyVessel::SeatEye);
            P->SetActorLocationAndRotation(Start,Aim);P->Ship->SetActorLocationAndRotation(Start,Aim);
            P->StopQuantum();P->LastArrival=INDEX_NONE;
            P->Freight->Stream(Start,Start);
            if(B.Source.StartsWith(TEXT("Freight/")))P->SelectFreight(P->Freight->ByCode(B.Source.Mid(8)));
            else if(B.Id==P->CityBeacon || P->OrbitalSignal(B.Id))P->Destination=B.Id;
            else P->MarkPosition(B.Label,Fix,B.Source);
            FString Result=TEXT("OK");
            if(P->PlottedBeacon()!=B.Id || !P->TargetPosition().Equals(Fix,1.))Result=TEXT("plot");
            P->TickQuantum(false,false,0,.25f);
            for(int K=0;K<4;++K)P->TickQuantum(true,false,0,.25f);
            int Cycles=0;
            while(P->AimedBeacon!=B.Id && Cycles<N){P->TickQuantum(false,false,1,.125f);++Cycles;}
            for(int K=0;K<25;++K)P->TickQuantum(false,false,0,.25f);
            if(Result==TEXT("OK") && (P->QuantumPhase()!=EQuantumPhase::Ready || P->DriveTarget!=B.Id))Result=TEXT("calibration");
            for(int K=0;K<4;++K)P->TickQuantum(false,true,0,.25f);
            const auto Advance=[&](float Step){
                if(auto* Array=P->ArrayActors.FindRef(B.Orbit).Get())Array->Tick(Step);
                P->TickQuantum(false,false,0,Step);
            };
            for(int K=0;K<10 && P->QuantumPhase()==EQuantumPhase::Aligning;++K)Advance(.5f);
            const bool Launched=P->QuantumPhase()==EQuantumPhase::Travelling && P->DriveTarget==B.Id;
            if(Result==TEXT("OK") && !Launched)Result=TEXT("launch");
            const double Duration=Launched?P->DriveRoute.Duration:0.;
            double Low=Start.Size()-SurveyTerrain::GroundRadius(Start);
            for(int K=0;K<36 && P->QuantumPhase()==EQuantumPhase::Travelling;++K)
            {
                Advance(.5f);
                const FVector At=P->ShipPosition();
                P->Freight->Stream(At,At);
                Low=FMath::Min(Low,At.Size()-SurveyTerrain::GroundRadius(At));
            }
            const double Release=FVector::Dist(P->ShipPosition(),P->BeaconPosition(B.Id))*1.e-5;
            if(Result==TEXT("OK") && (P->LastArrival!=B.Id || P->QuantumPhase()!=EQuantumPhase::Idle ||
                P->PlottedBeacon()!=B.Id || Low<=160. || FMath::Abs(Release-15.)>.01 || Duration<10. || Duration>15.))
                Result=TEXT("arrival");
            if(Result==TEXT("OK"))++Totals->Passed;
            else if(++Totals->Failed<=20)AddError(A.Source+TEXT(" -> ")+B.Source+TEXT(" / ")+Result);
            Rows+=FString::Printf(TEXT("%s,%s,%.6f,%.5f,%.6f,%.6f,%d,%s\n"),*A.Source,*B.Source,
                FVector::Distance(Start,Fix)*1.e-5,Duration,Low*1.e-5,Release,Cycles,*Result);
            if(To==N-1 && From%16==0)UE_LOG(LogTemp,Display,TEXT("QUANTUM_MATRIX origin %d/%d, completed %d, failed %d"),From+1,N,Totals->Passed,Totals->Failed);
        }
        if(!Rows.IsEmpty() && !FFileHelper::SaveStringToFile(Rows,*File,Encoding,&IFileManager::Get(),FILEWRITE_Append))
        {AddError(TEXT("Writing route ledger failed"));return true;}
        if(Totals->Next<N*N)return false;
        TestEqual(TEXT("All ordered routes arrived at their own destination"),Totals->Passed,N*(N-1));
        AddInfo(FString::Printf(TEXT("%d live beacons, %d successful native flights, %d failed; 40 km departure, 15 km release."),N,Totals->Passed,Totals->Failed));
        P->StopQuantum();P->ResetDeveloperPosition();P->Marks=SavedMarks;P->Destination=SavedDestination;
        return true;
    }));
    return true;
}
#endif
