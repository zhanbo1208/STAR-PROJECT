#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../StationResidence.h"
#include "../StationCity.h"
#include "../SurveyMode.h"
#include "../SurveyOrbitalStation.h"
#include "StationTestAudio.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Sound/SoundWave.h"

using namespace StationLife;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationMachineAudit,"StarProject.Orbit.StationMachineAudit",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationMachineAudit::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> It(W);if(!It)return false;
    auto& S=**It;auto& R=*S.Residence;
    const auto& Plan=R.Layout();
    const auto Before=R.SavedState();
    R.Restore(FStationLifeState());
    int Forge=0,Lab=0,Water=0,Belt=0,Parts=0;
    for(const auto& Entry:Plan.Machines) {
        const auto* D=Plan.Find(Entry.Key);
        if(!D || D->Zone!=2 || !R.Drives.Contains(D->Id)) {AddError(Entry.Key.ToString());continue;}
        const auto& Axes=R.Drives.FindChecked(Entry.Key);
        int Expected=0;
        switch(D->Action) {
            case EAction::Fabricate: ++Forge;Expected=7;break;
            case EAction::Analyse: ++Lab;Expected=5;break;
            case EAction::Purify: ++Water;Expected=4;break;
            case EAction::Dispatch: ++Belt;Expected=30;break;
            default:break;
        }
        if(Axes.Num()!=Expected)AddError(D->Id.ToString()+TEXT(" missing axes"));
        for(int I:Axes) {
            const auto& P=Plan.Props[I];
            if(!R.Models.FindRef(P.Mesh) || R.DrivePose(P).ContainsNaN())AddError(P.Mesh.ToString());
            else ++Parts;
        }
    }
    TestTrue(TEXT("All B workshops, labs, recovery and both lanes installed"),Forge>200 && Lab>150 && Water>100 && Belt==2);
    AddInfo(FString::Printf(TEXT("Drive inventory: %d presses, %d optical benches, %d recovery valves, %d transfer lines, %d parts"),Forge,Lab,Water,Belt,Parts));
    TestTrue(TEXT("Cooked solids and four different loops"),R.Models.FindRef(TEXT("DriveScopeBase")) &&
        R.Models.FindRef(TEXT("DriveForgeBase")) && R.ProcessClips.Num()==4);
    for(const auto& Clip:R.ProcessClips)TestTrue(TEXT("Loop, 4 s mono"),Clip && Clip->bLooping && Clip->NumChannels==1 && Clip->Duration>3.95f);
    FString Reply;
    for(const TCHAR* Id:{TEXT("B23-S3/Workshop2"),TEXT("B22-N3/Assay2"),TEXT("B/TRANSFER/1"),
        TEXT("B/TRANSFER/2"),TEXT("B/TRANSFER/1/OUT")})if(!TestNotNull(Id,Plan.Find(Id)))return false;
    const auto& A=*Plan.Find(TEXT("B23-S3/Workshop2"));
    const auto& B=*Plan.Find(TEXT("B22-N3/Assay2"));
    const auto& Belt1=*Plan.Find(TEXT("B/TRANSFER/1"));
    const auto& Belt2=*Plan.Find(TEXT("B/TRANSFER/2"));
    const auto& Claim=*Plan.Find(TEXT("B/TRANSFER/1/OUT"));
    auto Use=[&](const FDevice& D){return R.Use(D,D.Approach,Reply);};
    TestFalse(TEXT("Cannot collect without dispatch"),Use(Claim));
    TestFalse(TEXT("Cannot reach across the room"),R.Use(A,B.Approach,Reply));
    TestTrue(TEXT("Concurrent independent jobs"),Use(A)&&Use(B)&&Use(Belt1)&&Use(Belt2));
    R.Advance(1.2,S.WheelFrame().TransformPosition(A.Approach));
    TestTrue(TEXT("Bag cannot be collected mid-transfer"),!Use(Claim));
    TestTrue(TEXT("Pause former and one belt"),Use(A)&&Use(Belt1));
    const auto Saved=R.SavedState();
    R.Advance(12.,S.GetActorLocation());
    TestTrue(TEXT("Unattended sample complete, paused carriage holds"),R.Prompt(B).Contains(TEXT("Read")) &&
        R.Prompt(Belt2).Contains(TEXT("CLAIM")) && !Use(Claim) && R.Prompt(A).Contains(TEXT("Resume")));
    R.Restore(Saved);
    TestTrue(TEXT("Restore jobs, elapsed times and pauses"),R.SavedState().Cycles.Num()==4 &&
        R.SavedState().Cycles.FindChecked(A.Id).Paused && R.SavedState().Cycles.FindChecked(B.Id).Seconds==1.2f);
    TestTrue(TEXT("Resume and run offscreen"),Use(A)&&Use(Belt1));R.Advance(9.,S.GetActorLocation());
    TestTrue(TEXT("Wrong end rejects pickup, duplicate claim rejected"),!Use(Belt1)&&Use(Claim)&&!Use(Claim));
    TestTrue(TEXT("Belt stays empty until operator reloads"),R.SavedState().EmptyBelts.Contains(Belt1.Id) &&
        Use(Belt1) && !R.SavedState().EmptyBelts.Contains(Belt1.Id) && !R.SavedState().Cycles.Contains(Belt1.Id));
    TestTrue(TEXT("New seal enters inventory"),Use(A)&&R.SavedState().SpareSeals==1);
    const auto* Repair=Plan.Find(TEXT("B22E/REPAIR01"));
    TestTrue(TEXT("Kiln service consumes the seal once"),Repair && Use(*Repair) && Use(*Repair) &&
        R.SavedState().SpareSeals==0 && R.SavedState().FittedSeals==1);
    for(const TCHAR* Name:{TEXT("Basalt"),TEXT("Copper"),TEXT("Quartz")}) {
        TestTrue(TEXT("Different indexed samples yield distinct records"),Use(B) && Reply.Contains(Name));
        if(R.SavedState().Reports<3){Use(B);R.Advance(7.,S.GetActorLocation());}
    }
    R.Restore(Before);
    return true;
}


// Move the actual streaming origin before tracing every control through the
// cooked room and furniture colliders, including both endcaps of the wheel.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationProcessAccess,"StarProject.Orbit.StationProcessAccess",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationProcessAccess::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> It(W);if(!It)return false;
    auto& S=**It;auto& R=*S.Residence;
    APawn* P=W->GetFirstPlayerController()->GetPawn();if(!P)return false;
    const auto Previous=P->GetActorLocation();
    const auto Wheel=S.WheelFrame();
    int Checked=0,Blocked=0,Blind=0;
    for(const auto& D:R.Layout().Devices) {
        if(D.Machine.IsNone())continue;
        ++Checked;
        const FVector Up=-FVector(0,D.Approach.Y,D.Approach.Z).GetSafeNormal();
        const double Rise=MeridianHabitat::DeckRadiusCm(D.Approach)-FVector2D(D.Approach.Y,D.Approach.Z).Size();
        const auto Eye=D.Approach+Up*(175.-Rise);
        const auto Here=Wheel.TransformPosition(Eye);
        P->SetActorLocation(Here);
        S.City->SetViewAnchor(Here);R.Advance(0.,Here);
        const FVector Z=Wheel.TransformVectorNoScale(Up);
        if(W->OverlapBlockingTestByChannel(Here-Z*66.,FQuat::FindBetweenNormals(FVector::ZAxisVector,Z),
            ECC_GameTraceChannel1,FCollisionShape::MakeCapsule(32.,75.))) {
            if(++Blocked<=10)AddError(D.Id.ToString()+TEXT(" blocked approach"));
        }
        if(R.Focus(2,Eye,(D.Touch-Eye).GetSafeNormal())!=&D) {
            if(++Blind<=10)AddError(D.Id.ToString()+TEXT(" occluded console"));
        }
    }
    P->SetActorLocation(Previous);S.City->SetViewAnchor(Previous);R.Advance(0.,Previous);
    AddInfo(FString::Printf(TEXT("Checked %d controls: %d obstructed, %d not focusable"),Checked,Blocked,Blind));
    return TestTrue(TEXT("Every station has a clear interaction position"),Checked==R.Layout().Machines.Num()+2 && !Blocked && !Blind);
}

struct FMachineStop {
    const TCHAR* Id;
    const TCHAR* Name;
    const TCHAR* Loop;
    const TCHAR* Axis;
    double Seconds;
    FVector View,Look;
};
static const FMachineStop MachineStops[]={
    {TEXT("B23-S3/Workshop2"),TEXT("former"),TEXT("S_DriveForge"),TEXT("DriveNozzle"),8.,{4.36,2.17,2.02},{.14,0,1.84}},
    {TEXT("B22-N3/Assay2"),TEXT("optics"),TEXT("S_DriveScope"),TEXT("DriveOptics"),6.,{3.67,1.79,1.91},{.26,0,1.78}},
    {TEXT("B25-S3/Water2"),TEXT("pump"),TEXT("S_DrivePump"),TEXT("DriveValve"),5.,{2.47,1.46,.39},{-.25,0,.34}},
    {TEXT("B/TRANSFER/1"),TEXT("transfer"),TEXT("S_DriveRoller"),TEXT("DriveCases"),5.5,{4.85,2.20,1.87},{0,-.29,1.45}},
    {TEXT("B/TRANSFER/2"),TEXT("transfer2"),TEXT("S_DriveRoller"),TEXT("DriveCases"),5.5,{4.85,-2.20,1.87},{0,.29,1.45}}
};

class FStationMachineVisit final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    ASurveyOrbitalStation& S;
    UStationResidence& R;
    ASurveyPawn& P;
    APlayerController& PC;
    FStationLifeState Original;
    FStationTestAudio Audio;
    int Step=-1,Phase=0,Frame=0;
    double Age=0.;
    const FDevice* Device=nullptr;
    FTransform Home;
    FString Dir,Photo,Times=TEXT("frame,seconds,stop,phase\n");
    FDelegateHandle Capture,Tick;
    bool Film=false,PrevHUD=true,Held=false,Finished=false;
    void Shot(int W,int H,const TArray<FColor>& Pixels) {
        const FImageView View(Pixels.GetData(),W,H);
        if(Film) {
            Times+=FString::Printf(TEXT("%d,%.6f,%d,%d\n"),Frame,Audio.Elapsed(),Step,Phase);
            FImageUtils::SaveImageByExtension(*(Dir/TEXT("frames")/FString::Printf(TEXT("%06d.jpg"),Frame++)),View,93);
        }
        if(!Photo.IsEmpty()) {
            Test.TestTrue(TEXT("Saved control / work cycle"),FImageUtils::SaveImageByExtension(*(Dir/(Photo+TEXT(".jpg"))),View,96));Photo.Empty();
        }
    }
    void Snap(const TCHAR* Suffix) {
        Photo=FString(MachineStops[Step].Name)+Suffix;
        if(!Film)FScreenshotRequest::RequestScreenshot(false);
    }
    void Aim(FVector At,FVector To) {
        const auto Wheel=S.WheelFrame();
        const FVector Dirn=(To-At).GetSafeNormal(),Up=-FVector(0,At.Y,At.Z).GetSafeNormal();
        P.TeleportDeveloper(Wheel.TransformPosition(At),Wheel.TransformVectorNoScale(Dirn));
        P.BoardStationFrame(2);
        P.PersonVelocity=FVector::ZeroVector;P.JumpSpeed=0.;
        P.WheelHeading=FVector::VectorPlaneProject(Dirn,Up).GetSafeNormal();
        P.Pitch=FMath::RadiansToDegrees(FMath::Asin(Dirn.Dot(Up)));
        P.PublishStationEye();
    }
    void Key(bool Press) {
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,Press?IE_Pressed:IE_Released,Press?1.f:0.f));
        Held=Press;
    }
    void Next(int State){Phase=State;Age=0.;}
    FTransform Actual() {
        for(int I:R.Drives.FindChecked(Device->Id))if(R.Plan.Props[I].Mesh==MachineStops[Step].Axis) {
            const auto& E=R.Instances[I];
            FTransform Local;
            if(E.Group && E.Group->GetInstanceTransform(E.Slot,Local))return Local;
        }
        Test.AddError(TEXT("Streamed axis not present"));return FTransform::Identity;
    }
    bool Finish() {
        if(Finished)return true;
        Finished=true;
        if(Held)Key(false);
        UGameViewportClient::OnScreenshotCaptured().Remove(Capture);
        if(Film) {
            FCoreDelegates::OnBeginFrame.Remove(Tick);
            FFileHelper::SaveStringToFile(Times,*(Dir/TEXT("frames.csv")));
        }
        Audio.Finish(Dir/TEXT("Machinery.wav"),Test);
        PC.GetHUD()->bShowHUD=PrevHUD;R.Restore(Original);return true;
    }
public:
    FStationMachineVisit(FAutomationTestBase& In,ASurveyOrbitalStation& Station,ASurveyPawn& Pawn,APlayerController& Player)
        :Test(In),S(Station),R(*S.Residence),P(Pawn),PC(Player),Original(R.SavedState()) {
        FParse::Value(FCommandLine::Get(),TEXT("HabitatOutput="),Dir);
        R.Restore(FStationLifeState());
        PrevHUD=PC.GetHUD()->bShowHUD;PC.GetHUD()->bShowHUD=false;
        Test.TestTrue(TEXT("Capturing actual gameplay stereo bus"),Audio.Start(&P,75.f));
        Capture=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FStationMachineVisit::Shot);
        Film=FParse::Param(FCommandLine::Get(),TEXT("ProcessFilm"));
        if(Film) {
            IFileManager::Get().MakeDirectory(*(Dir/TEXT("frames")),true);
            Tick=FCoreDelegates::OnBeginFrame.AddLambda([](){FScreenshotRequest::RequestScreenshot(false);});
        }
    }
    ~FStationMachineVisit(){Finish();}
    bool Update()override {
        if(Held)Key(false);
        Age+=S.GetWorld()->GetDeltaSeconds();
        if(Age>14.) {Test.AddError(FString::Printf(TEXT("Timed out on machine %d stage %d"),Step,Phase));return Finish();}
        if(!Photo.IsEmpty())return false;
        if(Phase==0) {
            if(++Step==UE_ARRAY_COUNT(MachineStops)) {
                const auto& State=R.SavedState();
                Test.TestTrue(TEXT("All five controls released their outputs"),State.SpareSeals==1 && State.ClaimedCases==4 &&
                    State.WaterLitres==20 && State.Reports==1 && State.Cycles.IsEmpty());
                return Finish();
            }
            Device=R.Layout().Find(MachineStops[Step].Id);
            if(!Test.TestNotNull(TEXT("Installed control"),Device))return Finish();
            Aim(Device->Approach,Device->Touch);Next(1);return false;
        }
        const auto& V=MachineStops[Step];
        const auto Base=R.Plan.Machines.FindChecked(Device->Id);
        const auto* C=R.SavedState().Cycles.Find(Device->Id);
        auto Focused=[&](const FDevice* D){
            const auto Dirn=S.WheelFrame().InverseTransformVectorNoScale(PC.PlayerCameraManager->GetCameraRotation().Vector());
            return R.Focus(2,P.WheelEye,Dirn)==D && P.StationRegion()==2;
        };
        if(Phase==1 && Age>.86) {
            Test.AddInfo(FString::Printf(TEXT("Start %s at %.3f s, eye %s"),V.Name,Audio.Elapsed(),*Base.InverseTransformPosition(P.WheelEye).ToString()));
            if(!Test.TestTrue(FString(V.Name)+TEXT(" visible and selectable"),Focused(Device)))return Finish();
            Home=Actual();Snap(TEXT("-control"));Key(true);Next(2);
        } else if(Phase==2 && Age>.34) {
            if(!Test.TestTrue(TEXT("F started this job"),C!=nullptr))return Finish();
            Aim(Base.TransformPosition(V.View*100.),Base.TransformPosition(V.Look*100.));Next(3);
        } else if(Phase==3 && C && C->Seconds>V.Seconds*(Step==2?.19:.39)) {
            const int I=R.AudibleMachines.Find(Device->Id);
            if(!Test.TestTrue(TEXT("Local light and sound assigned"),I!=INDEX_NONE))return Finish();
            auto* A=R.Motors[I].Get();auto* Light=R.ProcessLights[I].Get();
            Test.TestTrue(FString(V.Name)+TEXT(" driven instance moved"),!Actual().Equals(Home,.005));
            Test.TestTrue(FString(V.Name)+TEXT(" local lamp energized"),Light->IsVisible() && Light->Intensity>300.f);
            Test.TestTrue(FString(V.Name)+TEXT(" spatial voice"),A->Sound && A->Sound->GetName()==V.Loop && A->IsPlaying() &&
                A->bAllowSpatialization && !A->IsVirtualized() && A->GetRelativeLocation().Equals(Light->GetRelativeLocation(),1.));
            Test.AddInfo(FString::Printf(TEXT("%s %s %.1f lm gain %.2f active %d"),V.Name,V.Loop,Light->Intensity,A->VolumeMultiplier,int(A->IsPlaying())));
            Snap(TEXT("-run"));Next(4);
        } else if(Phase==4 && C && C->Seconds>=V.Seconds) {
            const int I=R.AudibleMachines.Find(Device->Id);
            Test.TestTrue(TEXT("Green release light, stopped drive and audible chime"),I!=INDEX_NONE && R.ProcessLights[I]->Intensity==164.f &&
                !R.Motors[I]->IsPlaying() && R.Chimes.ContainsByPredicate([](const auto& A){return A->IsPlaying();}));
            if(Step>=3) {
                const auto A=Actual().GetLocation()-Home.GetLocation();
                Test.TestTrue(TEXT("Each pair crosses the whole belt in the correct direction"),FMath::IsNearlyEqual(A.Size(),666.,.1) &&
                    Base.InverseTransformVectorNoScale(A).Y*(Step==3?-1.:1.)>665.);
            }
            Snap(TEXT("-done"));Next(5);
        } else if(Phase==5 && Age>.64) {
            const auto* Exit=Step<3?Device:R.Plan.Find(FName(*(Device->Id.ToString()+TEXT("/OUT"))));
            if(!Test.TestNotNull(TEXT("Output station"),Exit))return Finish();
            Aim(Exit->Approach,Exit->Touch);Next(6);
        } else if(Phase==6 && Age>.59) {
            Key(true);Next(7);
        } else if(Phase==7 && Age>.51) {
            if(!Test.TestTrue(FString(V.Name)+TEXT(" collected with F"),!C))return Finish();
            Snap(TEXT("-receipt"));Next(0);
        }
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationMachineUse,"StarProject.Orbit.StationMachineUse",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationMachineUse::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> It(W);
    auto* PC=W->GetFirstPlayerController();auto* P=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!It || !P)return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStationMachineVisit>(*this,**It,*P,*PC));
    return true;
}
#endif

