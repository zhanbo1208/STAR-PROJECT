#include "StationResidence.h"
#include "SurveyOrbitalStation.h"
#include "MeridianCity.h"
#include "MeridianDistricts.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

using namespace StationLife;
namespace
{
struct FProcess {
    EAction Action;
    const TCHAR* Sound;
    const TCHAR* Label;
    const TCHAR* Start;
    const TCHAR* Collect;
    float Duration;
    FLinearColor Colour;
};
const FProcess Processes[]={
    {EAction::Fabricate,TEXT("Forge"),TEXT("SEAL FORMER"),TEXT("Print service seal"),TEXT("Take service seal"),8.f,{1.f,.38f,.085f}},
    {EAction::Analyse,TEXT("Scope"),TEXT("MINERAL OPTICS"),TEXT("Scan specimen"),TEXT("Read spectrum"),6.f,{.06f,.64f,1.f}},
    {EAction::Purify,TEXT("Pump"),TEXT("RECOVERY"),TEXT("Run water recovery"),TEXT("Release 20 L"),5.f,{.08f,1.f,.64f}},
    {EAction::Dispatch,TEXT("Roller"),TEXT("BAGGAGE"),TEXT("Send two cases"),TEXT("Claim two cases"),5.5f,{1.f,.58f,.13f}}
};
int ProcessIndex(EAction Action)
{
    for(int I=0;I<UE_ARRAY_COUNT(Processes);++I)if(Processes[I].Action==Action)return I;
    return INDEX_NONE;
}
const TCHAR* Samples[]={TEXT("M-04  /  Basalt"),TEXT("C-12  /  Copper"),TEXT("Q-08  /  Quartz")};
const TCHAR* Findings[]={TEXT("M-04  /  Basalt  /  Fe + Mg"),TEXT("C-12  /  Copper  /  Cu"),TEXT("Q-08  /  Quartz  /  SiO2")};
double Ease(double X,double A,double B){return FMath::SmoothStep(A,B,X);}
double Travel(double U)
{
    // Uniform transport with a 15 percent acceleration ramp at both ends.
    const double T=FMath::Min(U,1.-U);
    const double P=(T<.15?T*T/.30:T-.075)/.85;
    return U>.5?1.-P:P;
}
double Print(double U){return FMath::Clamp((U-.23)/.56,0.,1.);}
double Sweep(double U){return Ease(U,.0,.15)-Ease(U,.85,1.);}
double Index(uint8 Sample,double U){return 2.*UE_DOUBLE_PI*(1.-Sample/3.)*Ease(U,0.,.32);}
constexpr double Stroke=666.;
}

void FLayout::InstallMachines()
{
    Machines.Reset();
    const FColor Ice(135,232,221),Warm(255,209,139);
    auto Install=[&](FName Id,EAction Action,const FTransform& Base,int Side=1) {
        const auto& Job=Processes[ProcessIndex(Action)];
        auto Point=[&](FVector At) {return Base.TransformPosition(At*100.);};
        auto Mount=[&](FVector At) {return FTransform(Base.GetRotation(),Point(At));};
        auto Part=[&](FName Model,FVector At,bool Solid=false,FVector Delta=FVector::ZeroVector) {
            Props.Add({Model,Id,2,Mount(At),Mount(At+Delta),EMotion::Drive,Solid,155.f});
        };
        auto Control=[&](EAction Use,FVector Touch,FVector Stand,FVector Plate,FString Caption) {
            const bool Claim=Use==EAction::Claim;
            const FName Key=Claim?FName(*(Id.ToString()+TEXT("/OUT"))):Id;
            Devices.Add({Key,2,Use,Point(Touch),Point(Stand),{},Base.GetUnitAxis(EAxis::X),NAME_None,Id});
            Signs.Add({2,Mount(Plate),MoveTemp(Caption),8.4f,Claim?Ice:Warm,false});
        };
        Machines.Add(Id,Base);
        FVector Beacon;
        if(Action==EAction::Dispatch) {
            const double A=-3.33*Side;
            Control(Action,{2.72,A,1.53},{4.11,A,1.75},{2.67,A,2.41},TEXT("F   /   SEND BAGS"));
            Control(EAction::Claim,{2.72,-A,1.53},{4.11,-A,1.75},{2.67,-A,2.41},TEXT("F   /   CLAIM BAGS"));
            // Both rows have signed feed directions, measured from the concourse outwards.
            for(int I=0;I<26;++I)Part(TEXT("DriveRoller"),{0,-4.18+I*.333,.84},false,{0,-2*A,0});
            Part(TEXT("DriveCases"),{0,A,1.005},true,{0,-2*A,0});
            Beacon={2.37,0,3.22};
        } else if(Action==EAction::Purify) {
            Control(Action,{.14,0,0},{1.02,0,.33},{.18,0,.72},TEXT("F   /   RECOVER"));
            Part(TEXT("DriveValve"),{});
            Beacon={-.34,0,1.12};
        } else {
            const bool Forge=Action==EAction::Fabricate;
            Props.Add({Forge?TEXT("DriveForgeBase"):TEXT("DriveScopeBase"),NAME_None,2,Base,Base,EMotion::None,true,160.f});
            Control(Action,{1.98,-.89,1.51},{3.29,-.89,1.75},{1.94,-.89,2.05},
                FString::Printf(TEXT("F   /   %s"),Job.Label));
            if(Forge) {
                Part(TEXT("DriveArm"),{-1.01,0,2.54});
                Part(TEXT("DriveNozzle"),{.60,0,1.12});
                Part(TEXT("DriveChuck"),{0,0,.98});
                Part(TEXT("DriveSeal"),{0,0,1.12});
            } else {
                Part(TEXT("DriveSlide"),{0,0,.98});
                Part(TEXT("DriveOptics"),{.61,0,2.43});
            }
            Beacon={1.69,-1.34,1.911};
        }
        for(const TCHAR* Light:{TEXT("DriveRun"),TEXT("DriveReady"),TEXT("DriveHold")})Part(Light,Beacon);
    };

    // One rigid assembly per pad. The shell stretches slightly with parcel
    // length, but the spindle, printed ring and tooling always share a diameter.
    MeridianDistricts::ForEachPlot([&](int Zone,int Bay,int Half,int Band,const MeridianDistricts::FLot& Lot,const FTransform& Pose) {
        using namespace MeridianDistricts;
        const bool WaterPlant=Lot.Use==Water;
        if(!WaterPlant && Lot.Use!=Workshop && Lot.Use!=Assay)return;
        for(int Side:{-1,1})for(int Row=-1;Row<=1;++Row) {
            const double Y=Row*17.32;
            const double X=Side*(WaterPlant?7.35+Lot.Variant*1.35-2.76:8.6);
            const double Z=WaterPlant?1.43:.103+.00028*Y*Y;
            const FQuat R=Pose.GetRotation()*FQuat(FVector::ZAxisVector,Side>0?UE_DOUBLE_PI:0.);
            const FTransform Base(R,Pose.TransformPosition(FVector(X,Y,Z)*100.));
            if(Zone==1) {
                if(WaterPlant)Props.Add({TEXT("DriveValve"),NAME_None,1,Base,Base,EMotion::None,false,110.f});
                continue;
            }
            const FName Key(*FString::Printf(TEXT("B%02d-%c%d/%s%d"),FMath::Clamp(Bay+22,1,43),RowCode(Bay,Half),Band,
                Buildings[Lot.Use].Asset,Row+(Side<0?2:5)));
            Install(Key,WaterPlant?EAction::Purify:Lot.Use==Workshop?EAction::Fabricate:EAction::Analyse,Base);
        }
    });
    for(int S:{-1,1})Install(S<0?TEXT("B/TRANSFER/1"):TEXT("B/TRANSFER/2"),EAction::Dispatch,
        FTransform(FVector(53.21,S*7.8,0)*100.)*MeridianHabitat::DeckFrame(0,180.+MeridianCity::RailAzimuth),S);
}


FTransform UStationResidence::DrivePose(const FProp& P) const
{
    const auto* Cycle=State.Cycles.Find(P.Control);
    const auto* Device=Plan.Find(P.Control);
    if(!Device)return P.Closed;
    const auto& Job=Processes[ProcessIndex(Device->Action)];
    const double U=Cycle?FMath::Clamp(double(Cycle->Seconds/Job.Duration),0.,1.):0.;
    const bool Ready=U>=1.;
    const bool Live=Cycle && !Ready && !Cycle->Paused;
    FTransform T=P.Closed;
    auto Rotate=[&](FVector Axis,double Angle){T.SetRotation(T.GetRotation()*FQuat(Axis,Angle));};
    auto Offset=[&](FVector Delta){T.AddToTranslation(P.Closed.TransformVectorNoScale(Delta*100.));};
    const FName Part=P.Mesh;
    if(Part==TEXT("DriveRoller")) {
        const FVector Feed=P.Closed.InverseTransformPosition(P.Open.GetLocation());
        Rotate(FVector::XAxisVector,-Feed.Y*Travel(U)/14.9);
    } else if(Part==TEXT("DriveCases")) {
        T.SetLocation(FMath::Lerp(P.Closed.GetLocation(),P.Open.GetLocation(),Travel(U)));
        if(State.EmptyBelts.Contains(P.Control)) {
            Offset({0.,0.,-3.});T.SetScale3D(FVector(.0001));
        }
    } else if(Part==TEXT("DriveArm") || Part==TEXT("DriveNozzle")) {
        const double Az=.69*(1.-Sweep(U));
        if(Part==TEXT("DriveArm"))Rotate(FVector::ZAxisVector,Az);
        else {
            const double Down=Ease(U,.14,.23)-Ease(U,.79,.855);
            Offset({1.61*(FMath::Cos(Az)-1.),1.61*FMath::Sin(Az),.87*(1.-Down)+(.055+.525*Print(U))*Down});
        }
    } else if(Part==TEXT("DriveChuck") || Part==TEXT("DriveSeal")) {
        Rotate(FVector::ZAxisVector,Print(U)*12.*UE_DOUBLE_PI);
        if(Part==TEXT("DriveSeal"))T.SetScale3D(Cycle?FVector(1.,1.,FMath::Max(.008,Print(U))):FVector(.0001));
    } else if(Part==TEXT("DriveSlide")) {
        Rotate(FVector::ZAxisVector,Index(Cycle?Cycle->Sample:0,U));
    } else if(Part==TEXT("DriveOptics")) {
        const double StrokeDown=Ease(U,.32,.47)-Ease(U,.86,.99);
        Offset({0,0,StrokeDown*(-.61+.074*FMath::Cos(UE_DOUBLE_PI*18.*U))});
    } else if(Part==TEXT("DriveValve")) {
        Rotate(FVector::XAxisVector,UE_DOUBLE_PI*3.*(Ease(U,0.,.26)-Ease(U,.75,1.)));
    } else {
        const bool On=Part==TEXT("DriveRun")?Live:Part==TEXT("DriveReady")?Ready:Cycle && Cycle->Paused;
        if(!On)T.SetScale3D(FVector(.0001));
    }
    return T;
}

FString UStationResidence::MachinePrompt(const FDevice& D) const
{
    const auto* Device=Plan.Find(D.Machine);
    if(!Device)return {};
    const auto& Job=Processes[ProcessIndex(Device->Action)];
    const auto* Cycle=State.Cycles.Find(D.Machine);
    const bool Out=D.Action==EAction::Claim;
    if(!Cycle) {
        if(Out)return TEXT("Empty  /  send at other end");
        if(State.EmptyBelts.Contains(D.Machine))return TEXT("F  Load next pair");
        if(D.Action==EAction::Analyse)return FString::Printf(TEXT("F  Scan %s"),Samples[State.Reports%3]);
        return FString(TEXT("F  "))+Job.Start;
    }
    if(Cycle->Seconds>=Job.Duration) {
        if(D.Action==EAction::Dispatch)return TEXT("Ready  /  collect at CLAIM");
        return FString(TEXT("F  "))+Job.Collect;
    }
    const int Percent=FMath::FloorToInt(Cycle->Seconds/Job.Duration*100.);
    if(Out)return FString::Printf(TEXT("%s   %d%%"),Cycle->Paused?TEXT("Paused at SEND"):TEXT("In transit"),Percent);
    const TCHAR* Stage=Job.Label;
    if(D.Action==EAction::Analyse)Stage=Samples[Cycle->Sample];
    if(D.Action==EAction::Fabricate)Stage=Percent<23?TEXT("Aligning"):Percent<79?TEXT("Forming"):TEXT("Releasing");
    return FString::Printf(TEXT("%s  %d%%   F  %s"),Stage,Percent,Cycle->Paused?TEXT("Resume"):TEXT("Pause"));
}

bool UStationResidence::Operate(const FDevice& D,FString& Reply)
{
    const FName Id=D.Machine;
    const auto* Master=Plan.Find(Id);
    if(!Master)return false;
    const auto& Job=Processes[ProcessIndex(Master->Action)];
    auto* Cycle=State.Cycles.Find(Id);
    if(!Cycle) {
        if(D.Action==EAction::Claim){Reply=MachinePrompt(D);return false;}
        if(State.EmptyBelts.Remove(Id)) {
            Reply=TEXT("Loaded  /  F  Send two cases");RefreshProps(Id);return true;
        }
        auto& New=State.Cycles.Add(Id);
        if(D.Action==EAction::Analyse)New.Sample=State.Reports%3;
        Reply=MachinePrompt(D);
    } else if(Cycle->Seconds<Job.Duration) {
        if(D.Action==EAction::Claim){Reply=MachinePrompt(D);return false;}
        Cycle->Paused=!Cycle->Paused;
        Reply=MachinePrompt(D);
    } else {
        switch(D.Action) {
        case EAction::Fabricate:
            ++State.SpareSeals;
            Reply=TEXT("Seal packed  /  Kiln 04 repair");break;
        case EAction::Analyse:
            Reply=Findings[Cycle->Sample];State.LastReport=FName(*Reply);++State.Reports;break;
        case EAction::Purify:
            State.WaterLitres+=20;
            Reply=FString::Printf(TEXT("Tank +20 L  /  %d L recovered"),State.WaterLitres);break;
        case EAction::Claim:
            State.EmptyBelts.Add(Id);
            State.ClaimedCases+=2;Reply=FString::Printf(TEXT("Claimed pair  /  %d cases"),State.ClaimedCases);break;
        default:Reply=MachinePrompt(D);return false;
        }
        State.Cycles.Remove(Id);
    }
    RefreshProps(Id);
    return true;
}

void UStationResidence::RestoreMachines()
{
    for(auto It=State.Cycles.CreateIterator();It;++It) {
        const auto* D=Plan.Find(It.Key());
        const int K=D?ProcessIndex(D->Action):INDEX_NONE;
        auto& C=It.Value();
        if(K==INDEX_NONE || !FMath::IsFinite(C.Seconds) || C.Seconds<0. || C.Sample>=3) {It.RemoveCurrent();continue;}
        C.Seconds=FMath::Min(C.Seconds,Processes[K].Duration);
        if(C.Seconds>=Processes[K].Duration)C.Paused=false;
    }
    for(auto It=State.EmptyBelts.CreateIterator();It;++It) {
        const auto* D=Plan.Find(*It);
        if(!D || D->Action!=EAction::Dispatch || State.Cycles.Contains(*It))It.RemoveCurrent();
    }
    State.Reports=FMath::Max(0,State.Reports);
    for(auto& Voice:Motors)Voice->Stop();
    for(auto& Chime:Chimes)Chime->Stop();
    for(auto& Lamp:ProcessLights)Lamp->SetVisibility(false);
    for(auto& Id:AudibleMachines)Id=NAME_None;
}


void UStationResidence::InstallProcessAudio()
{
    auto Clip=[](const TCHAR* Name) {
        return LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Survey/OrbitalStation/City/Blocks/S_Drive%s"),Name));
    };
    for(const auto& Job:Processes)ProcessClips.Add(Clip(Job.Sound));
    auto* Wheel=OwnerStation->ResidenceParent(2);
    auto Speaker=[&]() {
        auto* A=NewObject<UAudioComponent>(OwnerStation);
        A->bAutoActivate=false;A->bAllowSpatialization=true;A->SetupAttachment(Wheel);
        FSoundAttenuationSettings Shape;
        Shape.bSpatialize=true;Shape.bAttenuate=true;Shape.AttenuationShapeExtents=FVector(185.,0,0);
        Shape.FalloffDistance=1360.;A->AdjustAttenuation(Shape);
        A->RegisterComponent();return A;
    };
    for(int I=0;I<6;++I) {
        auto* L=NewObject<UPointLightComponent>(OwnerStation);
        L->SetupAttachment(Wheel);L->SetMobility(EComponentMobility::Movable);L->SetVisibility(false);
        L->SetIntensityUnits(ELightUnits::Lumens);L->SetAttenuationRadius(307.f);L->SetSourceRadius(15.f);
        L->SetCastShadows(false);L->SetSpecularScale(.42f);L->RegisterComponent();
        ProcessLights.Add(L);Motors.Add(Speaker());AudibleMachines.Add(NAME_None);
    }
    auto* Released=Clip(TEXT("Release"));
    for(int I=0;I<3;++I) {
        auto* A=Speaker();A->SetSound(Released);A->SetVolumeMultiplier(.57f);Chimes.Add(A);
    }
}

void UStationResidence::AdvanceMachines(double Dt,int Zone,FVector Eye)
{
    // Only in-flight jobs are advanced. The mesh, collision, audio and lamp
    // sample the same clock even after a restore or a visit to the other disc.
    struct FSource { FName Id; int Kind; double Distance; FVector Point; float U; bool Running; };
    TArray<FSource,TInlineAllocator<8>> Nearby;
    for(auto& Item:State.Cycles) {
        const FName Id=Item.Key;
        const auto& D=*Plan.Find(Id);
        const auto& Base=Plan.Machines.FindChecked(Id);
        const int K=ProcessIndex(D.Action);
        const auto& Job=Processes[K];
        auto& C=Item.Value;
        const bool Advanced=C.Seconds<Job.Duration && !C.Paused;
        if(Advanced) {
            C.Seconds=FMath::Min(float(C.Seconds+Dt),Job.Duration);
            RefreshProps(Id);
        }
        if(Zone!=2 || C.Paused || FVector::DistSquared(Base.GetLocation(),Eye)>FMath::Square(2140.))continue;
        const float U=C.Seconds/Job.Duration;
        FVector Point;
        if(D.Action==EAction::Dispatch) {
            const double Side=Base.InverseTransformPosition(D.Touch).Y<0.?1.:-1.;
            Point=Base.TransformPosition({81.,Side*(Stroke*Travel(U)-Stroke*.5),228.});
        } else if(D.Action==EAction::Purify)Point=Base.TransformPosition({98.,-22.,52.});
        else if(D.Action==EAction::Fabricate)Point=Base.TransformPosition({114.,19.,159.+52.*Print(U)});
        else Point=Base.TransformPosition({102.,32.,205.+8.*FMath::Cos(U*18.*UE_DOUBLE_PI)});
        const double Dist=FVector::DistSquared(Point,Eye);
        if(Dist>FMath::Square(1560.))continue;
        if(Advanced && U>=1.f) {
            auto* Chime=Chimes[NextChime].Get();NextChime=(NextChime+1)%Chimes.Num();
            Chime->SetRelativeLocation(Point);Chime->Play();
        }
        Nearby.Add({Id,K,Dist,Point,U,U<1.f});
    }
    if(Nearby.Num()==0 && !AudibleMachines.ContainsByPredicate([](FName Id){return !Id.IsNone();}))return;
    Nearby.Sort([](const FSource& A,const FSource& B) {
        return A.Running!=B.Running?A.Running:A.Distance<B.Distance;
    });
    Nearby.SetNum(FMath::Min(Nearby.Num(),Motors.Num()));
    for(int I=0;I<Motors.Num();++I)if(!AudibleMachines[I].IsNone() &&
        !Nearby.ContainsByPredicate([&](const FSource& V){return V.Id==AudibleMachines[I];})) {
        Motors[I]->Stop();ProcessLights[I]->SetVisibility(false);AudibleMachines[I]=NAME_None;
    }
    for(const auto& V:Nearby) {
        int I=AudibleMachines.Find(V.Id);
        if(I==INDEX_NONE) {
            I=AudibleMachines.Find(NAME_None);AudibleMachines[I]=V.Id;
            Motors[I]->SetSound(ProcessClips[V.Kind]);
        }
        const auto& Job=Processes[V.Kind];
        auto* L=ProcessLights[I].Get();
        L->SetRelativeLocation(V.Point);
        L->SetLightColor(V.Running?Job.Colour:FLinearColor(.095f,1.f,.45f));
        const double Mod=.88+.12*FMath::Sin(V.U*UE_DOUBLE_PI*Job.Duration*(V.Kind==0?7.:3.));
        L->SetIntensity(V.Running?float(Mod*(V.Kind==0?565.:V.Kind==3?510.:415.)):164.f);
        L->SetVisibility(true);
        auto* A=Motors[I].Get();
        if(!V.Running) {if(A->IsPlaying())A->Stop();continue;}
        A->SetRelativeLocation(V.Point);A->SetVolumeMultiplier(.47f+.19f*Sweep(V.U));
        A->SetPitchMultiplier(.75f+.25f*Sweep(V.U)+.043f*Mod);
        if(!A->IsPlaying() && A->Sound)A->Play(FMath::Fmod(V.U*Job.Duration,4.f));
    }
}

