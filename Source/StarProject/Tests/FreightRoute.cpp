#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "../SurveyFreight.h"
#include "../SurveyTerrain.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "SurveyTestUI.h"
#include "SurveyFlightFixture.h"
#include "FreightVoyage.h"
#include "InputKeyEventArgs.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "DynamicRHI.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_4.h>
#include <d3d12.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
using SurveyTestUI::FindButton;

FString OutputDir()
{
    FString Path=FPaths::ProjectSavedDir()/TEXT("FreightSurvey");
    FParse::Value(FCommandLine::Get(),TEXT("FreightEvidence="),Path);
    IFileManager::Get().MakeDirectory(*Path,true);
    return Path;
}
bool StartAt(ASurveyPawn* P,FVector Eye,FVector Ship,FVector Forward,bool Flying,bool CurrentLayout=false)
{
    FString Profile;
    if(!FParse::Value(FCommandLine::Get(),TEXT("SurveyTestProfile="),Profile))return false;
    auto* Save=NewObject<USurveyJournal>();Save->Version=2;Save->Generation=FDateTime::UtcNow().GetTicks();
    Save->FreightLayout=CurrentLayout?1:0;
    Save->Pilot=FSurveyFix::At(Eye);Save->Vessel=FSurveyFix::At(Ship);
    Save->Forward=Save->ShipForward=Forward;Save->Flying=Flying;Save->VesselLanded=Save->PilotLanded=!Flying;
    const FString Slot=TEXT("SurveyTest_")+Profile+FString::FromInt(Save->Generation%2);
    return UGameplayStatics::SaveGameToSlot(Save,Slot,0) && P->ContinueCheckpoint();
}
enum class ELeg { Dispatch,Select,Close,Door,Open,Inside,Seat,Board,Climb,Quantum,Cruise,Descend,Stand,Aisle,Hatch,Unlatch,Stairs,Desk,Assay,Return,Finish };
const TCHAR* Stages[]={TEXT("Dispatch"),TEXT("SelectMine"),TEXT("CloseBook"),TEXT("ApproachHatch"),TEXT("OpenHatch"),TEXT("EnterCabin"),
    TEXT("WalkToSeat"),TEXT("Board"),TEXT("Takeoff"),TEXT("Quantum"),TEXT("ShortFinal"),TEXT("Land"),TEXT("LeaveSeat"),TEXT("Aisle"),TEXT("Hatch"),
    TEXT("DeployStairs"),TEXT("WalkOff"),TEXT("AssayDesk"),TEXT("ReadManifest"),TEXT("SetReturn"),TEXT("Finish")};
class FHaul final:public IAutomationLatentCommand
{
public:
    FHaul(ASurveyPawn* InPilot,const FFreightSite& From,const FFreightSite& To,FAutomationTestBase& InTest,bool InDelivery=false,EVoyagePart InPart=EVoyagePart::Control):
        P(InPilot),Hub(From),Mine(To),Test(InTest),Delivery(InDelivery),Part(InPart)
    {
        PC=CastChecked<APlayerController>(P->GetController());
        Film=FParse::Param(FCommandLine::Get(),TEXT("FreightFilm"));
        if(Film){
            Dir=OutputDir()/TEXT("film");IFileManager::Get().MakeDirectory(*Dir,true);
            Handle=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FHaul::Capture);
        }
        Heading=FVector::VectorPlaneProject(Mine.Pad()-Hub.Pad(),Hub.Up).GetSafeNormal();
        Frame=FRotationMatrix::MakeFromZX(Hub.Up,Heading).ToQuat();
        AroundBow=Frame.UnrotateVector(Hub.Desk()-P->ShipPosition()).Y>0.;
        Pad=Mine.Pad();Start=FPlatformTime::Seconds();
    }
    ~FHaul(){if(Film)UGameViewportClient::OnScreenshotCaptured().Remove(Handle);}
    bool Update() override
    {
        if(Part!=EVoyagePart::Control && Test.HasAnyErrors())return End();
        if(!Started) {
            Started=true;
            if(Part==EVoyagePart::ToExchange || Part==EVoyagePart::ToClaim)Stage=ELeg::Quantum;
            if(Part==EVoyagePart::Collect) {
                Frame=FSurveyFlightFixture::HullOrientation(*P);
                AroundBow=Frame.UnrotateVector(Hub.Desk()-P->ShipPosition()).Y>0.;
            }
            if(Delivery && Stage==ELeg::Dispatch)MeasureLoad(TEXT("empty"),0.);
        }
        NextKeys.Reset();const double Dt=P->GetWorld()->GetDeltaSeconds();Age+=Dt;
        const FVector Eye=P->GetActorLocation(),Ship=P->ShipPosition();
        const FVector Local=Frame.UnrotateVector(Eye-Ship);
        const FVector Rem=Frame.UnrotateVector(Pad-Ship);
        bool Done=false;
        auto Click=[&](const FString& Prefix){
            if(Age<1.)return false;
            auto B=FindButton(GEngine->GameViewport->GetWindow().ToSharedRef(),Prefix);
            if(B){B->SimulateClick();return true;}return false;
        };
        switch(Stage){
        case ELeg::Dispatch: if(Age>.6)NextKeys.Add(EKeys::F);Done=P->FreightContext!=INDEX_NONE;break;
        case ELeg::Select:
            if (Delivery)
            {
                const auto* Contract = P->Contracts().Find(TEXT("SP-0001"));
                if (!Contract) return End();
                const auto State = Contract->Stage();
                if (State == EContractStage::Available) Click(TEXT("Accept Aster Regional Supply"));
                else if (State == EContractStage::Reserved) Click(TEXT("Collect Industrial Tools"));
                Done = P->Contracts().Find(TEXT("SP-0001")) && P->Contracts().Find(TEXT("SP-0001"))->Stage() == EContractStage::InTransit;
            }
            else Done=Click(Mine.Code+TEXT("   "));
            if(Done)Test.TestTrue(TEXT("Dispatch plotted selected mine"),P->TargetLabel(P->Destination).StartsWith(Mine.Code));
            break;
        case ELeg::Close: Done=Click(TEXT("Return to view"));break;
        case ELeg::Door:
            if(AroundBow && Waypoint==0){if(Move({1120.-Local.X,0,0},45.))++Waypoint;}
            else if(AroundBow && Waypoint==1){if(Move({0,-480.-Local.Y,0},45.))++Waypoint;}
            else Done=Move({220.-Local.X,-386.-Local.Y,0.},28.);
            break;
        case ELeg::Open:
            if(Part==EVoyagePart::Collect && FSurveyFlightFixture::HatchOpen(*P)){Done=true;break;}
            if(Age<.24)NextKeys.Add(EKeys::F);Done=Age>2.45;break;
        case ELeg::Inside: Done=Move({220.-Local.X,-Local.Y,0.},28.) && P->InCabin();break;
        case ELeg::Seat: Done=Local.X>=420.;if(!Done)NextKeys.Add(EKeys::W);break;
        case ELeg::Board: Done=P->IsFlying();if(!Done)NextKeys.Add(EKeys::F);break;
        case ELeg::Climb:
            Done=Ship.Size()>SurveyTerrain::MeanRadius+11.5e5;
            if(!Done){NextKeys.Add(EKeys::SpaceBar);NextKeys.Add(EKeys::LeftShift);}
            break;
        case ELeg::Quantum:{
            const auto Phase=P->QuantumPhase();
            if(Phase==EQuantumPhase::Travelling) {
                EnteredDrive=true;
                // Use the ordinary long-press cancel in space. Fly the entire
                // atmosphere crossing and terminal descent by thruster.
                if(Part==EVoyagePart::ToClaim)NextKeys.Add(EKeys::B);
            }
            else if(EnteredDrive){
                Done=true;
                if(Part==EVoyagePart::ToClaim) {
                    const auto Air=P->EnvironmentAt(Ship);
                    Test.TestTrue(TEXT("Manual return starts above visible atmosphere"),Air.DatumM>Air.VisibleTopM);
                } else Test.TestTrue(TEXT("Drive released 15 km from the selected mine"),FMath::Abs(FVector::Distance(Ship,Pad)-15.e5)<15000.);
            }else{
                Aim(Pad-Ship,Dt);
                if(Phase==EQuantumPhase::Idle)NextKeys.Add(EKeys::B);
                if(Phase==EQuantumPhase::Ready)NextKeys.Add(EKeys::LeftMouseButton);
            }
            break;}
        case ELeg::Cruise:{
            if(Part==EVoyagePart::ToClaim) {
                // A long diagonal descent must not toggle lateral thrusters on
                // alternate frames. Point down the approach, translate along
                // one axis and level for the existing last-mile controller.
                const FVector Path=Pad+Mine.Up*2400.-Ship;
                const auto* Job=P->Contracts().Find(TEXT("SP-0001"));
                if(!Job || Job->Cargo.IsEmpty()){Test.AddError(TEXT("Missing return cargo"));return End();}
                if(Age>=NextReport) {
                    const auto Sample=P->EnvironmentAt(Ship);
                    UE_LOG(LogTemp,Display,TEXT("RETURN descent %.2f s, datum %.1f m, range %.1f m, speed %.1f m/s, condition %.5f"),
                        Age,Sample.DatumM,Path.Size()*.01,FSurveyFlightFixture::Velocity(*P).Size()*.01,Job->Cargo[0].Condition);
                    NextReport+=30.;
                }
                if(Path.SizeSquared()>FMath::Square(10000.*100.)) {
                    Aim(Path,Dt);
                    if(P->GetActorForwardVector().Dot(Path.GetSafeNormal())>.999) {
                        NextKeys.Add(EKeys::W);NextKeys.Add(EKeys::LeftShift);
                    }
                    break;
                }
            }
            // At release, fly the last 15 km by thruster. Follow a level
            // attitude and translate to a point above the actual skid deck.
            const FVector BerthHeading=Part==EVoyagePart::ToExchange ?
                FVector::VectorPlaneProject(Hub.Pad()-Pad,Mine.Up).GetSafeNormal() :
                FVector::VectorPlaneProject(Pad-Hub.Pad(),Mine.Up).GetSafeNormal();
            Aim(BerthHeading,Dt);
            const FQuat Hull=P->GetActorQuat();
            const FVector LocalUp=Hull.UnrotateVector(Mine.Up);
            const double Roll=FMath::RadiansToDegrees(FMath::Atan2(LocalUp.Y,LocalUp.Z));
            const double Rate=FSurveyFlightFixture::RollRate(*P);
            const double RollError=Roll-Rate*FMath::Abs(Rate)/(2.*185.);
            if(FMath::Abs(RollError)>.17)NextKeys.Add(RollError>0?EKeys::E:EKeys::Q);
            const FVector Goal=Pad+Mine.Up*2400.;
            const FVector Delta=Goal-Ship;
            const double Distance=Delta.Size();
            const FVector Vel=FSurveyFlightFixture::Velocity(*P);
            const double Brake=FMath::Max(140.,Vel.SizeSquared()/(2.*9000.)+Vel.Size()*.16);
            if(Distance>FMath::Max(10000.,Brake+1800.))NextKeys.Add(EKeys::LeftShift);
            else if(Distance<2300.)NextKeys.Add(EKeys::LeftAlt);
            const FVector Correction=Hull.UnrotateVector(Delta-Vel*FMath::Min(.8,Vel.Size()/24000.+.11));
            const double Gate=FMath::Max(16.,Correction.GetAbsMax()*.27);
            if(FMath::Abs(Correction.X)>Gate)NextKeys.Add(Correction.X>0?EKeys::W:EKeys::S);
            if(FMath::Abs(Correction.Y)>Gate)NextKeys.Add(Correction.Y>0?EKeys::D:EKeys::A);
            if(FMath::Abs(Correction.Z)>Gate)NextKeys.Add(Correction.Z>0?EKeys::SpaceBar:EKeys::LeftControl);
            Done=Distance<60. && Vel.Size()<300. && FMath::Abs(Roll)<.7 && FMath::Abs(LocalUp.X)<.004;
            break;}
        case ELeg::Descend:
            Done=P->IsShipLanded();
            if(!Done){NextKeys.Add(EKeys::LeftControl);if(P->Altitude()<1100.)NextKeys.Add(EKeys::LeftAlt);}
            else{
                Frame=P->GetActorQuat();
                AroundBow=Frame.UnrotateVector(Mine.Desk()-Ship).Y>0.;Waypoint=0;
                Test.TestTrue(TEXT("Four skids settled on assigned berth"),FVector::Dist(Ship,Pad+Mine.Up*220.)<150.);
            }
            break;
        case ELeg::Stand: Done=P->InCabin();if(!Done)NextKeys.Add(EKeys::F);break;
        case ELeg::Aisle: Done=Local.X<225.;if(!Done)NextKeys.Add(EKeys::S);break;
        case ELeg::Hatch: Done=Local.Y< -69.;if(!Done)NextKeys.Add(EKeys::A);break;
        case ELeg::Unlatch:
            // The outbound launch hatch stays open throughout the haul.
            Done=true;
            break;
        case ELeg::Stairs: Done=!P->InCabin() && Local.Y< -365.;if(!Done)NextKeys.Add(EKeys::A);break;
        case ELeg::Desk:
            if(AroundBow && Waypoint==0){if(Move({1120.-Local.X,0,0},45.))++Waypoint;}
            else if(AroundBow && Waypoint==1){if(Move({0,480.-Local.Y,0},45.))++Waypoint;}
            else Done=Move(P->GetActorQuat().UnrotateVector(Mine.Desk()-Eye),45.);
            break;
        case ELeg::Assay: Done=P->FreightContext==P->Freight->ByCode(Mine.Code);if(!Done)NextKeys.Add(EKeys::F);break;
        case ELeg::Return:
            if (Delivery)
            {
                if (Age >= 1. && !SavedAtArrival)
                {
                    if (!Test.TestTrue(TEXT("Saved in-transit cargo at the delivery terminal"), P->WriteCheckpoint())) return End();
                    SavedAtArrival = true;
                }
                if (SavedAtArrival) Click(TEXT("Deliver and settle"));
                const auto* Receipt=P->Contracts().Find(TEXT("SP-0001"));
                Done=Receipt && Receipt->Stage()==EContractStage::Settled;
                if(Part==EVoyagePart::ToClaim && Receipt) {
                    if(!Receipt->RejectionReason.IsEmpty()) {
                        Test.AddError(FString::Printf(TEXT("Inspection at Claim 01 rejected shipment: %s"),*Receipt->RejectionReason));
                        return End();
                    }
                    // The economy explicitly records a completed handover as
                    // Failed when the original reward is forfeited in full.
                    if(Receipt->Stage()==EContractStage::Failed && Receipt->LateDeduction==Receipt->Terms.Reward &&
                       Receipt->ClosedAt>=Receipt->LastHandoverAt && Receipt->LastHandoverAt>Receipt->AcceptedAt)
                        Done=true;
                }
            }
            else Done=Click(TEXT("Return to  ")+Hub.Code);
            break;
        case ELeg::Finish:
            if(Age>1.){
                Test.TestTrue(TEXT("Pilot is standing at mine terminal"),!P->IsFlying() && !P->InCabin() && FVector::Dist(Eye,Mine.Desk())<350.);
                if (Delivery)
                {
                    const auto& Economy = P->Contracts().Get();
                    const auto* Job = P->Contracts().Find(TEXT("SP-0001"));
                    const int64 SettledBalance = Economy.Balance;
                    MeasureLoad(TEXT("settled"),0.);
                    if(Job) {
                        const FString Bill=FString::Printf(TEXT("reward,prepaid,allocated,late,damage,insurance,balance,manual_km,operating_s,jumps\n%lld,%lld,%lld,%lld,%lld,%lld,%lld,%.6f,%.6f,%d\n"),
                            Job->Terms.Reward,Job->PrepaidTravel,Job->AllocatedCost,Job->LateDeduction,Job->DamageDeduction,
                            Job->InsuranceCompensation,Economy.Balance,Job->ManualKm,Job->OperatingSeconds,Job->LocalJumps);
                        Test.AddInfo(Bill);
                        Test.TestTrue(TEXT("Saved live manifest"),FFileHelper::SaveStringToFile(Bill,*(OutputDir()/TEXT("bill.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
                    }
                    if(Part==EVoyagePart::ToClaim) {
                        const FString DestinationHolder=Mine.Code+TEXT("/DELIVERY/01");
                        const int Count=Economy.Ledger.FilterByPredicate([](const auto& Line){
                            return Line.Key==TEXT("SP-0001/settlement");
                        }).Num();
                        Test.TestTrue(TEXT("All cargo handed over, inspected and billed exactly once"),Job &&
                            Job->RejectionReason.IsEmpty() && Job->LastHandoverAt>Job->AcceptedAt &&
                            Job->ClosedAt>=Job->LastHandoverAt && Economy.Valid() && Count==1 &&
                            Job->OperatingSeconds>0. && Job->ManualKm>0. && Job->LocalJumps==2 &&
                            Job->Cargo.Num()==2 && Job->Cargo[0].Holder==DestinationHolder &&
                            Job->Cargo[1].Holder==DestinationHolder && P->Contracts().LoadedKg()==0.);
                        if(Job) {
                            const bool Forfeit=Job->LateDeduction==Job->Terms.Reward;
                            Test.TestTrue(TEXT("Original deadline and result apply on the detour"),
                                Forfeit ? Job->Stage()==EContractStage::Failed && Economy.Deliveries==0 :
                                Job->Stage()==EContractStage::Settled && Economy.Deliveries==1);
                            const FString Inspection=FString::Printf(TEXT("outcome,allowed_s,actual_s,packages,condition,ledger_entries\n%s,%.4f,%.4f,%d,%.6f,%d\n"),
                                Forfeit?TEXT("Failed_Late"):TEXT("Settled"),Job->Terms.AllowedSeconds,Job->ClosedAt-Job->AcceptedAt,
                                Job->Cargo.Num(),Job->Cargo.IsEmpty()?0.:Job->Cargo[0].Condition,Count);
                            Test.AddInfo(Inspection);
                            Test.TestTrue(TEXT("Saved inspection result"),FFileHelper::SaveStringToFile(Inspection,*(OutputDir()/TEXT("inspection.csv")),
                                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
                        }
                        P->Contracts().ExportTelemetry(TEXT("SP-0001"));
                        P->CloseNavigation();
                        Test.TestTrue(TEXT("Saved diversion settlement"),P->WriteCheckpoint());
                        return End();
                    }
                    Test.TestTrue(TEXT("Applied pickup and settlement once"), Job && Economy.Valid() && Economy.Ledger.Num() >= 3 && Economy.Deliveries == 1);
                    Test.TestTrue(TEXT("Observed manual flight and one quantum leg"), Job && Job->OperatingSeconds > 0. && Job->ManualKm > 0. && Job->LocalJumps == 1);
                    if (Film) P->Contracts().ExportTelemetry(TEXT("SP-0001"));
                    P->CloseNavigation();
                    if (!Test.TestTrue(TEXT("Saved the settled shipment"), P->WriteCheckpoint())) return End();
                    Test.TestTrue(TEXT("Older checkpoint restores cargo in transit"), P->ContinueCheckpoint(true) &&
                        P->Contracts().Find(TEXT("SP-0001")) && P->Contracts().Find(TEXT("SP-0001"))->Stage() == EContractStage::InTransit && P->Contracts().Get().Ledger.Num() >= 2);
                    Test.TestTrue(TEXT("Latest checkpoint restores the settlement"), P->ContinueCheckpoint() &&
                        P->Contracts().Find(TEXT("SP-0001")) && P->Contracts().Find(TEXT("SP-0001"))->Stage() == EContractStage::Settled && P->Contracts().Get().Balance == SettledBalance);
                    return End();
                }
                Test.TestTrue(TEXT("Manifest sets original regional hub as return waypoint"),P->TargetLabel(P->Destination).StartsWith(Hub.Code));
                P->CloseNavigation();
                Test.TestTrue(TEXT("Saved return destination at mine"),P->WriteCheckpoint());return End();
            }break;
        }
        if(Film && FPlatformTime::Seconds()-LastShot>.10 && !FScreenshotRequest::IsScreenshotRequested()){
            LastShot=FPlatformTime::Seconds();
            const bool UI=P->FreightContext!=INDEX_NONE || Stage==ELeg::Close || Stage==ELeg::Finish;
            FScreenshotRequest::RequestScreenshot(UI);
        }
        if(Done){
            UE_LOG(LogTemp,Display,TEXT("FREIGHT_ROUTE %s complete %.2fs, eye %s"),Stages[int(Stage)],Age,*Eye.ToString());
            if(Stage==ELeg::Select && Delivery)MeasureLoad(TEXT("loaded"),60.);
            if((Part==EVoyagePart::ToExchange && Stage==ELeg::Desk) ||
               (Part==EVoyagePart::Collect && Stage==ELeg::Board))return End();
            Age=0.;NextKeys.Reset();Stage=ELeg(int(Stage)+1);
        }else if(Age>(Stage==ELeg::Cruise?(Part==EVoyagePart::ToClaim?900.:155.):Stage==ELeg::Climb?100.:Stage==ELeg::Quantum?65.:40.)){
            Test.AddError(FString::Printf(TEXT("Timed out %s: local %s remaining %s landed %d cabin %d context %d altitude %.2f"),
                Stages[int(Stage)],*Local.ToString(),*Rem.ToString(),P->IsShipLanded(),P->InCabin(),P->FreightContext,P->Altitude()));return End();
        }
        Apply();return false;
    }
private:
    ASurveyPawn* P; APlayerController* PC=nullptr;FFreightSite Hub,Mine;FAutomationTestBase& Test;
    FVector Heading,Pad;FQuat Frame;bool AroundBow=false;int Waypoint=0;double Age=0.,Start=0.,LastShot=0.;ELeg Stage=ELeg::Dispatch;
    bool Delivery=false,SavedAtArrival=false;
    EVoyagePart Part=EVoyagePart::Control;
    bool Started=false;
    double NextReport=0.;
    void MeasureLoad(const TCHAR* Label,double Expected)
    {
        using namespace SurveyFlight;
        auto Model=FShipModel::Load();
        Model.FreeFlight=false;
        const double Cargo=P->Contracts().LoadedKg();
        Test.TestEqual(TEXT("Live cargo mass (kg)"),Cargo,Expected,.001);
        Test.TestEqual(TEXT("Mass from loaded manifest (kg)"),P->ShipMassKg(),Model.DryMassKg+Expected,.001);
        const FSurveyEnvironment Vacuum;
        const auto Accel=Integrate(Model,Cargo,Vacuum,FQuat::Identity,{},{FVector::XAxisVector,{},true,false},.1);
        const auto Brake=Integrate(Model,Cargo,Vacuum,FQuat::Identity,{350.,0.,0.},{{},FVector::XAxisVector},10.);
        const FString Row=FString::Printf(TEXT("%s,%.3f,%.3f,%.9f,%.9f,%lld\n"),Label,Cargo,P->ShipMassKg(),
            Accel.VelocityMS.X/.1,Brake.TravelM.X,P->Contracts().Get().Balance);
        const FString File=OutputDir()/TEXT("manifest.csv");
        const FString Header=Expected==0. && !FCString::Strcmp(Label,TEXT("empty"))?
            TEXT("state,cargo_kg,total_kg,acceleration_ms2,stop_350_m,balance\n"):TEXT("");
        Test.TestTrue(TEXT("Saved load sample"),FFileHelper::SaveStringToFile(Header+Row,*File,
            FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),Header.IsEmpty()?FILEWRITE_Append:0));
        Test.AddInfo(Row);
    }
    bool Film=false,EnteredDrive=false;int Frames=0;FDelegateHandle Handle;FString Dir,Timing;TSet<FKey> Held,NextKeys;
    void Aim(FVector Direction,double Dt)
    {
        const FVector Local=P->GetActorQuat().UnrotateVector(Direction.GetSafeNormal());
        const double Yaw=FMath::RadiansToDegrees(FMath::Atan2(Local.Y,Local.X));
        const double Pitch=FMath::RadiansToDegrees(FMath::Atan2(Local.Z,Local.Size2D()));
        auto Mouse=[&](FKey K,double Angle){
            const double Axis=FMath::Clamp(Angle*.60,-75.*Dt,75.*Dt)/(.07*.45);
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Axis,Axis,1));
        };
        Mouse(EKeys::MouseX,Yaw);Mouse(EKeys::MouseY,Pitch);
    }
    bool Move(FVector Delta,double Tol)
    {
        if(Delta.Size2D()<Tol)return true;
        const double Limit=FMath::Max(Tol*.4,FMath::Max(FMath::Abs(Delta.X),FMath::Abs(Delta.Y))*.14);
        if(FMath::Abs(Delta.X)>Limit)NextKeys.Add(Delta.X>0?EKeys::W:EKeys::S);
        if(FMath::Abs(Delta.Y)>Limit)NextKeys.Add(Delta.Y>0?EKeys::D:EKeys::A);
        return false;
    }
    void Apply(){
        for(auto K:Held)if(!NextKeys.Contains(K))PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Released,0.));
        for(auto K:NextKeys)if(!Held.Contains(K))PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Pressed,1.));
        Held=NextKeys;
    }
    void Capture(int W,int H,const TArray<FColor>& Pixels){
        const FString File=FString::Printf(TEXT("%05d.jpg"),Frames++);
        if(!FImageUtils::SaveImageByExtension(*(Dir/File),FImageView(Pixels.GetData(),W,H),89))Test.AddError(TEXT("Film capture failed"));
        Timing+=FString::Printf(TEXT("%.6f %s %s\n"),FPlatformTime::Seconds()-Start,*File,Stages[int(Stage)]);
    }
    bool End(){NextKeys.Reset();Apply();if(Film)FFileHelper::SaveStringToFile(Timing,*(Dir/TEXT("timing.txt")));return true;}
};

class FHubApproach final:public IAutomationLatentCommand
{
public:
    FHubApproach(ASurveyPawn* Pilot,const FFreightSite& Site,FAutomationTestBase& Check):P(Pilot),Hub(Site),Test(Check)
    {
        PC=CastChecked<APlayerController>(P->GetController());
#if PLATFORM_WINDOWS
        if(FString(GDynamicRHI->GetName())==TEXT("D3D12")){
            auto* Device=static_cast<ID3D12Device*>(GDynamicRHI->RHIGetNativeDevice());
            IDXGIFactory4* Factory=nullptr;
            if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&Factory)))){
                Factory->EnumAdapterByLuid(Device->GetAdapterLuid(),IID_PPV_ARGS(&Adapter));Factory->Release();
            }
        }
#endif
        Pad=Hub.Pad();Id=P->Freight->ByCode(Hub.Code);
    }
    ~FHubApproach(){
#if PLATFORM_WINDOWS
        if(Adapter)Adapter->Release();
#endif
    }
    bool Update() override
    {
        const double Now=FPlatformTime::Seconds();
        if(!Start){Start=Prev=Now;return false;}
        double MiB=-1.;
#if PLATFORM_WINDOWS
        DXGI_QUERY_VIDEO_MEMORY_INFO Info{};
        if(Adapter && SUCCEEDED(Adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&Info)))MiB=Info.CurrentUsage/1048576.;
#endif
        const double D=FVector::Dist(Pad,P->ShipPosition())*.01;
        const int Tier=P->Freight->LoadedTier(Id);
        Rows+=FString::Printf(TEXT("%.5f %.3f %.2f %d %.2f %d\n"),Now-Start,(Now-Prev)*1000.,D,Tier,MiB,Hold>0.);
        Prev=Now;
        if(!Moving && !Hold){Key(EKeys::W,true);Key(EKeys::LeftShift,true);Moving=true;}
        if(Moving){
            const bool Descend=P->Altitude()>26000.;
            if(PC->IsInputKeyDown(EKeys::LeftControl)!=Descend)Key(EKeys::LeftControl,Descend);
        }
        if(Moving && D<650.){Key(EKeys::W,false);Key(EKeys::LeftShift,false);Key(EKeys::LeftControl,false);Moving=false;Hold=Now;}
        if((Hold && Now-Hold>6.) || Now-Start>150.){
            Key(EKeys::W,false);Key(EKeys::LeftShift,false);
            Test.TestTrue(TEXT("Arrived in near tier in manual cruise"),Hold>0. && Tier==3);
            Test.TestTrue(TEXT("Process local VRAM measured"),MiB>0.);
            FFileHelper::SaveStringToFile(Rows,*(OutputDir()/TEXT("approach-frames.txt")));
            const int Count=P->Freight->LoadedCount();
            const FVector Far=-Hub.Up*(SurveyTerrain::MeanRadius+8.e6);
            P->Freight->Stream(Far,Far);
            Test.TestTrue(TEXT("Departed hub released"),P->Freight->LoadedTier(Id)==0);
            P->Freight->Stream(P->ShipPosition(),P->ShipPosition());
            Test.TestEqual(TEXT("Returning restores same number of active sites"),P->Freight->LoadedCount(),Count);
            Test.TestEqual(TEXT("Returned hub has near geometry"),P->Freight->LoadedTier(Id),3);
            int Copies=0;
            for(TActorIterator<AActor> It(P->GetWorld());It;++It)if(It->ActorHasTag(FName(*Hub.Code)))++Copies;
            Test.TestEqual(TEXT("One live actor owns returned facility"),Copies,1);
            return true;
        }
        return false;
    }
private:
    ASurveyPawn* P;APlayerController* PC=nullptr;FFreightSite Hub;FAutomationTestBase& Test;int Id=0;
    FVector Pad;double Start=0.,Prev=0.,Hold=0.;bool Moving=false;FString Rows=TEXT("seconds wall_ms distance_m tier process_local_mib stable\n");
#if PLATFORM_WINDOWS
    IDXGIAdapter3* Adapter=nullptr;
#endif
    void Key(FKey K,bool Down){PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));}
};
}
void EnqueueCargoLeg(FAutomationTestBase& Test,ASurveyPawn& Pawn,EVoyagePart Part)
{
    const auto& Catalog=*Pawn.Freight;
    const int Hub=Catalog.ByCode(TEXT("RF-01")),Claim=Catalog.ByCode(TEXT("R01-D1-S001"));
    if(Hub==INDEX_NONE || Claim==INDEX_NONE){Test.AddError(TEXT("Missing Aster sites"));return;}
    const bool First=Part==EVoyagePart::ToExchange;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHaul>(&Pawn,Catalog.Sites()[First?Claim:Hub],
        Catalog.Sites()[First?Hub:Claim],Test,!First,Part));
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreightHaul,"StarProject.Freight.Haul",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFreightHaul::RunTest(const FString&)
{
    FString Profile;
    if(!FParse::Value(FCommandLine::Get(),TEXT("SurveyTestProfile="),Profile)){AddInfo(TEXT("Route requires isolated SurveyTestProfile"));return true;}
    auto* P=CastChecked<ASurveyPawn>(GEngine->GameViewport->GetWorld()->GetFirstPlayerController()->GetPawn());
    auto* N=P->Freight.Get();
    FString Approach;
    if(FParse::Value(FCommandLine::Get(),TEXT("FreightShortFinal="),Approach)){
        const int Target=N->ByCode(Approach);
        if(Target<0)return false;
        const auto& S=N->Sites()[Target];
        const FVector X=S.Frame.GetUnitAxis(EAxis::X);
        const FVector Start=S.Pad()-X*3500.+S.Up*820.;
        if(!StartAt(P,Start,Start,X,true))return false;
        P->SelectFreight(Target);
        return TestTrue(TEXT("Prepared isolated hands-on short final"),P->WriteCheckpoint());
    }
    const int H=N->ByCode(TEXT("RF-01")),M=N->ByCode(FParse::Param(FCommandLine::Get(),TEXT("MediumHaul"))?TEXT("R01-D1-M001"):TEXT("R01-D1-S001"));
    if(H<0 || M<0)return false;
    const auto Hub=N->Sites()[H],Mine=N->Sites()[M];
    const FVector Heading=FVector::VectorPlaneProject(Mine.Pad()-Hub.Pad(),Hub.Up).GetSafeNormal();
    if(FParse::Param(FCommandLine::Get(),TEXT("VerifyFreightRestart"))){
        TestTrue(TEXT("Restart recovered pilot standing at assay terminal"),FVector::Dist(P->GetActorLocation(),Mine.Desk())<350. && !P->IsFlying());
        TestTrue(TEXT("Restart recovered same regional beacon"),P->TargetLabel(P->Destination).StartsWith(Hub.Code) && FVector::Dist(P->TargetPosition(),Hub.Pad())<5.);
        TestTrue(TEXT("Restored ship is supported at mine"),P->IsShipLanded() && FVector::Dist(P->ShipPosition(),Mine.Pad())<400.);
        AddInfo(FString::Printf(TEXT("Restored ship relative to berth (cm) %s; landed %d"),*Mine.Frame.InverseTransformVectorNoScale(P->ShipPosition()-Mine.Pad()).ToString(),P->IsShipLanded()));
        return true;
    }
    if(!TestTrue(TEXT("Start at dispatch on isolated landed checkpoint"),StartAt(P,Hub.Desk(),Hub.Pad()+Hub.Up*220.,Heading,false)))return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHaul>(P,Hub,Mine,*this));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAsterDeliveryRoundTrip, "StarProject.Missions.DeliveryRoundTrip",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FAsterDeliveryRoundTrip::RunTest(const FString&)
{
    FString Profile;
    if (!FParse::Value(FCommandLine::Get(), TEXT("SurveyTestProfile="), Profile) || Profile.IsEmpty())
    {
        AddError(TEXT("Supply an isolated -SurveyTestProfile=AsterDelivery"));
        return false;
    }
    auto* P = CastChecked<ASurveyPawn>(GEngine->GameViewport->GetWorld()->GetFirstPlayerController()->GetPawn());
    const auto* N = P->Freight.Get();
    const int32 HubIndex = N->ByCode(TEXT("RF-01"));
    const int32 MineIndex = N->ByCode(TEXT("R01-D1-S001"));
    if (!TestTrue(TEXT("Aster route exists in the live freight catalog"), HubIndex != INDEX_NONE && MineIndex != INDEX_NONE))
        return false;
    const auto& Hub = N->Sites()[HubIndex];
    const auto& Mine = N->Sites()[MineIndex];
    if (FParse::Param(FCommandLine::Get(), TEXT("VerifyDeliveryRestart")))
    {
        const auto* Job = P->Contracts().Find(TEXT("SP-0001"));
        return TestTrue(TEXT("Restart preserved the settled delivery, cargo custody, and accounting"),
            Job && Job->Stage() == EContractStage::Settled && P->Contracts().Get().Valid() &&
            P->IsShipLanded() && FVector::Dist(P->GetActorLocation(), Mine.Desk()) < 350.);
    }
    const FVector Heading = FVector::VectorPlaneProject(Mine.Pad() - Hub.Pad(), Hub.Up).GetSafeNormal();
    if (!TestTrue(TEXT("Started at the existing Aster dispatch terminal"),
        StartAt(P, Hub.Desk(), Hub.Pad() + Hub.Up * 220., Heading, false, true)))
        return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHaul>(P, Hub, Mine, *this, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreightRelocation,"StarProject.Freight.LegacyLayout",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFreightRelocation::RunTest(const FString&)
{
    FString Profile;
    if(!FParse::Value(FCommandLine::Get(),TEXT("SurveyTestProfile="),Profile)){AddInfo(TEXT("Requires isolated SurveyTestProfile"));return true;}
    auto* P=CastChecked<ASurveyPawn>(GEngine->GameViewport->GetWorld()->GetFirstPlayerController()->GetPawn());
    const auto& Site=P->Freight->Sites()[P->Freight->ByCode(TEXT("R01-D1-S001"))];
    const FVector OldUp=FRotator(-.24421712,2.28990634,0.).Vector();
    const FVector OldPad=OldUp*(SurveyTerrain::GroundRadius(OldUp)+29.);
    const FVector East=FVector::UpVector.Cross(OldUp).GetSafeNormal();
    const FVector Along=OldUp.Cross(East).RotateAngleAxis(-337.6122,OldUp);
    const FQuat Q=FRotationMatrix::MakeFromZX(OldUp,Along).ToQuat();
    auto* Old=NewObject<USurveyJournal>();Old->Version=2;Old->Generation=FDateTime::UtcNow().GetTicks();
    Old->Pilot=FSurveyFix::At(OldPad+Q.RotateVector(FVector(220,1000,175)));
    Old->Vessel=FSurveyFix::At(OldPad+OldUp*220.);Old->Forward=Old->ShipForward=Along;
    FSurveyMark Named;Named.Name=TEXT("My assay station");Named.Source=TEXT("Freight/")+Site.Code;Named.Fix=FSurveyFix::At(OldPad);
    FSurveyMark Field=Named;Field.Name=TEXT("Unassigned survey");Field.Source=TEXT("");
    Old->Marks={Named,Field};Old->Destination=20;
    if(!TestTrue(TEXT("Restore previous shipping layout"),UGameplayStatics::SaveGameToSlot(Old,TEXT("SurveyTest_")+Profile+FString::FromInt(Old->Generation%2),0) && P->ContinueCheckpoint()))return false;
    TestTrue(TEXT("Parked hull and pilot moved with the station and are supported"),
        FVector::Dist(P->ShipPosition(),Site.Pad()+Site.Up*220.)<40. && FVector::Dist(P->GetActorLocation(),Site.Desk())<65. && P->IsShipLanded());
    TestTrue(TEXT("Named mark kept its ID, name and current berth"),P->Destination==20 && P->TargetLabel(20)==Named.Name && P->TargetPosition().Equals(Site.Pad(),1.));
    TestTrue(TEXT("Player geographic mark kept its original fix"),P->Marks.Num()==2 && P->Marks[1].Fix.Resolve().Equals(OldPad,1.));
    P->MarkPosition(Site.Name,Site.Pad(),Named.Source);
    TestTrue(TEXT("Repeat selection kept a single renamed mark"),P->Marks.Num()==2 && P->Destination==20 && P->TargetLabel(20)==Named.Name);
    TestTrue(TEXT("New checkpoint restarts at relocated station"),P->WriteCheckpoint() && P->ContinueCheckpoint() && P->TargetPosition().Equals(Site.Pad(),1.) && FVector::Dist(P->GetActorLocation(),Site.Desk())<65.);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreightPerf,"StarProject.Freight.FirstApproach",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFreightPerf::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("MeasureFreight"))){AddInfo(TEXT("Use -MeasureFreight with an isolated profile"));return true;}
    auto* P=CastChecked<ASurveyPawn>(GEngine->GameViewport->GetWorld()->GetFirstPlayerController()->GetPawn());
    const auto Hub=P->Freight->Sites()[P->Freight->RegionHub(0)];
    const FVector Start=Hub.At(-26000.,0.,400.);
    const FVector Direction=FVector::VectorPlaneProject(Hub.Pad()-Start,Start.GetSafeNormal()).GetSafeNormal();
    if(!StartAt(P,Start,Start,Direction,true))return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHubApproach>(P,Hub,*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreightRemote,"StarProject.Freight.PolarBeacon",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFreightRemote::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("FlyPolarFreight"))){AddInfo(TEXT("Use -FlyPolarFreight and an isolated profile"));return true;}
    auto* PC=GEngine->GameViewport->GetWorld()->GetFirstPlayerController();
    auto* P=CastChecked<ASurveyPawn>(PC->GetPawn());
    const int Id=P->Freight->ByCode(TEXT("RF-06"));
    if(Id==INDEX_NONE)return false;
    const auto S=P->Freight->Sites()[Id];
    const FVector Start=(SurveyTerrain::MeanRadius+1400000.)*FVector::XAxisVector;
    if(!StartAt(P,Start,Start,FVector::VectorPlaneProject(S.Pad()-Start,Start.GetSafeNormal()).GetSafeNormal(),true))return false;
    P->OpenNavigation();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>(
        [=,this,Age=0.,Travel=0.,Selected=false,Released=false,Entered=false,Last=Start,Length=0.]()mutable{
            const double Dt=P->GetWorld()->GetDeltaSeconds();Age+=Dt;
            auto Key=[PC](FKey K,bool On){if(PC->IsInputKeyDown(K)!=On)PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,On?IE_Pressed:IE_Released,On?1.:0.));};
            if(!Selected && Age>1.){
                auto B=FindButton(GEngine->GameViewport->GetWindow().ToSharedRef(),S.Code+TEXT("   "));
                if(B){B->SimulateClick();P->CloseNavigation();Selected=true;}
            }
            if(!Selected)return Age>10.?(AddError(TEXT("Polar hub missing from default navigation")),true):false;
            const FVector Pos=P->ShipPosition(),Target=P->TargetPosition(),Delta=Target-Pos;
            const double Range=Delta.Size()*.01;
            Length+=FVector::Dist(Last,Pos)*.01;Last=Pos;
            const auto Phase=P->QuantumPhase();
            if(!Released && Entered && Phase==EQuantumPhase::Idle){
                TestTrue(TEXT("Polar freight dropped to manual flight at 15 km"),FMath::Abs(Range-15000.)<85.);
                Released=true;
            }
            if(Phase==EQuantumPhase::Travelling){Travel+=Dt;Entered=true;}
            else{
                const FVector Local=P->GetActorQuat().UnrotateVector(Delta.GetSafeNormal());
                const double Yaw=FMath::RadiansToDegrees(FMath::Atan2(Local.Y,Local.X)),Pitch=FMath::RadiansToDegrees(FMath::Atan2(Local.Z,Local.Size2D()));
                auto Mouse=[=](FKey K,double A){PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Axis,FMath::Clamp(A*.65,-80.*Dt,80.*Dt)/(.07*.45),1));};
                Mouse(EKeys::MouseX,Yaw);Mouse(EKeys::MouseY,Pitch);
            }
            Key(EKeys::B,!Released && Phase==EQuantumPhase::Idle);
            Key(EKeys::LeftMouseButton,Phase==EQuantumPhase::Ready);
            Key(EKeys::W,Released && Range>320.);Key(EKeys::LeftShift,Released && Range>320.);
            if(Released && Range<=320.){
                TestTrue(TEXT("Polar terminal streamed beneath the approaching ship"),P->Freight->LoadedTier(Id)==3);
                AddInfo(FString::Printf(TEXT("RF-06 reached within %.1f m using the existing drive and manual flight. Distance flown %.2f km, quantum %.2f s, total %.2f s."),Range,Length*.001,Travel,Age));
                FScreenshotRequest::RequestScreenshot(OutputDir()/TEXT("RF-06-arrival.png"),false,false);
                return true;
            }
            if(Age>300.){Key(EKeys::B,false);Key(EKeys::W,false);Key(EKeys::LeftShift,false);Key(EKeys::LeftMouseButton,false);
                AddError(FString::Printf(TEXT("Polar flight timed out at %.1f m phase %d, %.1f s quantum"),Range,int(Phase),Travel));return true;}
            return false;
        }));
    return true;
}
#endif
