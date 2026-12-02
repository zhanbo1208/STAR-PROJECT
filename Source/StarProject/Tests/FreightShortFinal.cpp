#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// A reviewer flies one input at a time from the rendered cockpit. The file is
// read only in this explicitly requested isolated Development automation case.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreightShortFinal,"StarProject.Freight.ReviewLanding",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFreightShortFinal::RunTest(const FString&)
{
    FString Dir,Profile;
    if(!FParse::Value(FCommandLine::Get(),TEXT("FreightReviewDir="),Dir) ||
       !FParse::Value(FCommandLine::Get(),TEXT("SurveyTestProfile="),Profile)){
        AddInfo(TEXT("Requires a prepared short final and an isolated review directory"));return true;
    }
    auto* PC=GEngine->GameViewport->GetWorld()->GetFirstPlayerController();auto* P=CastChecked<ASurveyPawn>(PC->GetPawn());
    IFileManager::Get().MakeDirectory(*Dir,true);
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>(
        [=,this,Last=-1,Active=FKey(),Until=0.,Ready=0.,Shot=-1,Start=FPlatformTime::Seconds()]()mutable{
            const double Now=FPlatformTime::Seconds();
            if(Now-Start>600.){AddError(TEXT("Landing review expired"));return true;}
            if(Active.IsValid()){
                if(Now<Until)return false;
                PC->InputKey(FInputKeyEventArgs::CreateSimulated(Active,IE_Released,0.));Active=FKey();Ready=Now+.35;
            }
            if(Ready && Now<Ready)return false;
            if(Shot!=Last){
                const FVector Local=P->GetActorQuat().UnrotateVector(P->TargetPosition()-P->GetActorLocation())*.01;
                UE_LOG(LogTemp,Display,TEXT("REVIEW %d target %s offset_m %s clearance_m %.3f landed %d flying %d cabin %d"),Last,
                    *P->TargetLabel(P->Destination),*Local.ToString(),P->SurfaceClearance()*.01,P->IsShipLanded(),P->IsFlying(),P->InCabin());
                FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("view-%02d.png"),Last),false,false);
                Shot=Last;
            }
            FString Input;
            if(!FFileHelper::LoadFileToString(Input,*(Dir/TEXT("input.txt"))))return false;
            TArray<FString> Words;Input.ParseIntoArrayWS(Words);
            if(Words.Num()!=3)return false;
            const int Seq=FCString::Atoi(*Words[0]);
            if(Seq<=Last)return false;
            Last=Seq;
            if(Words[1]==TEXT("finish")){
                TestTrue(TEXT("Pilot commanded touchdown and left the ship"),P->IsShipLanded() && !P->IsFlying() && !P->InCabin());
                return true;
            }
            if(Words[1]==TEXT("view"))return false;
            const FKey Key(*Words[1]);
            if(Key!=EKeys::W && Key!=EKeys::S && Key!=EKeys::A && Key!=EKeys::D && Key!=EKeys::F &&
               Key!=EKeys::SpaceBar && Key!=EKeys::LeftControl){AddError(TEXT("Unknown review input"));return true;}
            Active=Key;
            Until=Now+FMath::Clamp(FCString::Atod(*Words[2]),.04,3.);
            UE_LOG(LogTemp,Display,TEXT("REVIEW input %s"),*Input.TrimStartAndEnd());
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,IE_Pressed,1.));
            return false;
        }));
    return true;
}
#endif
