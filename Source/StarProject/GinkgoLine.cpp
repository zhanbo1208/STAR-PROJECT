#include "GinkgoLine.h"
#include "StationCity.h"
#include "StationResidence.h"
#include "SurveyOrbitalStation.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/PlayerController.h"

int FGinkgoLine::Platform(FVector WheelCm,FVector& P)
{
    using namespace GinkgoStreet;
    if(WheelCm.X> -8020. || WheelCm.X< -10450. || WheelCm.Y<0.)return INDEX_NONE;
    const double A=FMath::RadiansToDegrees(FMath::Atan2(WheelCm.Z,WheelCm.Y));
    const int Stop=FMath::RoundToInt((A-Bearing)/AngleStep);
    if(Stop<0 || Stop>=Stops || FMath::Abs(Angle(Stop)-A)>.91)return INDEX_NONE;
    P=Frame(Stop).InverseTransformPosition(WheelCm)*.01+FVector(0.,0.,ServiceDrop);
    return P.X>.43 && P.X<(Stop?19.67:23.29) && FMath::Abs(P.Y)<29.44 && P.Z>-.05 && P.Z<4.64?Stop:INDEX_NONE;
}

int FGinkgoLine::Coach(FVector P)
{
    using namespace GinkgoStreet;
    if(FMath::Abs(P.X-LocalRailX)>1.605 || P.Z<.08 || P.Z>2.7)return INDEX_NONE;
    for(int I:{0,1})if(FMath::Abs(P.Y-(I?SecondCarY:FirstCarY))<=7.78)return I;
    return INDEX_NONE;
}

bool FGinkgoLine::Door(double Y,double Clearance)
{
    using namespace GinkgoStreet;
    for(double Centre:{FirstCarY,SecondCarY})
        if(FMath::Abs(FMath::Abs(Y-Centre)-DoorOffset)<DoorHalf-Clearance)return true;
    return false;
}

void FGinkgoLine::Request(int Stop)
{
    if(Stop<0 || Stop>=GinkgoStreet::Stops)return;
    if(Phase==EPhase::Open && Stop!=At) {
        To=Stop;Elapsed=0.;Phase=EPhase::Closing;Waiting=INDEX_NONE;
    } else if(Phase==EPhase::Closing && Stop==At) {
        To=At;Phase=EPhase::Opening;Waiting=INDEX_NONE;
    } else if(Stop!=To)Waiting=Stop;
}

void FGinkgoLine::Advance(double Seconds,bool Occupied)
{
    // Consume the full tick across phase boundaries. A smooth velocity ramp
    // starts and ends at rest, with zero acceleration at both transitions.
    while(Seconds>0.) {
        if(Phase==EPhase::Open){
            if(Waiting==INDEX_NONE || Waiting==At)return;
            const double Hold=FMath::Min(Seconds,10.-Elapsed);
            Elapsed+=Hold;Seconds-=Hold;
            if(Elapsed>=10.)Request(Waiting);
            continue;
        }
        if(Phase==EPhase::Closing && Occupied){Request(At);continue;}
        if(Phase==EPhase::Closing || Phase==EPhase::Opening) {
            const bool Closing=Phase==EPhase::Closing;
            const double Need=(Closing?Aperture:1.-Aperture)*Slide;
            if(Seconds<Need) {Aperture+=Seconds*(Closing?-1.:1.)/Slide;return;}
            Seconds-=Need;Aperture=Closing?0.:1.;Elapsed=0.;
            Phase=Closing?EPhase::Running:EPhase::Open;
            continue;
        }
        const double Time=Duration();
        const double Tick=FMath::Min(Time-Elapsed,Seconds);
        Elapsed+=Tick;Seconds-=Tick;
        const double T=FMath::Min(Elapsed,Time-Elapsed);
        const double U=FMath::Min(1.,T/Ramp);
        const double Integral=T<Ramp?Ramp*U*U*U*(1.-U*.5):T-Ramp*.5;
        const double Rate=(To-At)/(Time-Ramp);
        Position=Elapsed<Time*.5?At+Rate*Integral:To-Rate*Integral;
        Speed=FMath::Abs(Rate)*U*U*(3.-2.*U)*GinkgoStreet::TrackRadius*FMath::DegreesToRadians(GinkgoStreet::AngleStep);
        if(Elapsed>=Time) {
            Direction=To>At?1:-1;At=To;Position=At;Speed=0.;Elapsed=0.;Phase=EPhase::Opening;
        }
    }
}

FString FGinkgoLine::State() const
{
    const auto Name=FString::Printf(TEXT("L%02d  %s"),To+1,GinkgoStreet::StopName(To));
    switch(Phase){
    case EPhase::Running:return FString::Printf(TEXT("%s   /   %02d s"),*Name,FMath::CeilToInt(Remaining()));
    case EPhase::Closing:return TEXT("CLOSING   >   ")+Name;
    case EPhase::Opening:return TEXT("OPENING   /   ")+Name;
    default:return Name;
    }
}

void UStationResidence::MoveCoachSeats(FQuat Q)
{
    // Restore from the authored anchors instead of integrating last frame's
    // positions. Keep the interaction grid and the visual coach in phase.
    for(int N=0;N<Plan.CoachSeats.Num();++N) {
        const int I=Plan.FirstCoachSeat+N;
        const auto& Rest=Plan.CoachSeats[N];auto& D=Plan.Devices[I];
        const auto Prev=Plan.Cell(D.Touch);
        D.Touch=Q.RotateVector(Rest.Touch);D.Approach=Q.RotateVector(Rest.Approach);
        D.Seated=Q.RotateVector(Rest.Seated);D.Facing=Q.RotateVector(Rest.Facing);
        const auto Now=Plan.Cell(D.Touch);
        if(Now!=Prev) {
            Plan.DeviceCells.FindChecked(Prev).RemoveSingleSwap(I);
            Plan.DeviceCells.FindOrAdd(Now).Add(I);
        }
    }
}

void UStationCity::PlaceLocal()
{
    LocalCars->SetRelativeTransform(WestLine.Pose());
    if(Station->Residence->Ready())Station->Residence->MoveCoachSeats(WestLine.Rotation());
    for(int I=0;I<LocalLeaves.Num();++I) {
        auto* Leaf=LocalLeaves[I].Get();
        const int Bank=I/8-1;
        const double GapFraction=(Bank<0 || WestLine.At==Bank)?FMath::SmoothStep(0.,1.,WestLine.Aperture):0.;
        const double Y=((I%8)<4?GinkgoStreet::FirstCarY:GinkgoStreet::SecondCarY)
            +((I%4)<2?-1.:1.)*GinkgoStreet::DoorOffset;
        auto P=Leaf->GetRelativeLocation();
        P.Y=100.*(Y+(I%2?1.:-1.)*(.507+1.075*GapFraction));
        Leaf->SetRelativeLocation(P);
    }
}

void UStationCity::AdvanceLocal(double Dt)
{
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const APawn* Pilot=PC?PC->GetPawn():nullptr;
    // Pawn and car are both still in the previous wheel pose here.
    const FVector P=Pilot?LocalFrame().InverseTransformPosition(Pilot->GetActorLocation())*.01:FVector::ZeroVector;
    const bool Blocked=FGinkgoLine::InThreshold(P);
    const auto Previous=WestLine.Phase;
    WestLine.Advance(Dt,Blocked);
    if(Previous!=FGinkgoLine::EPhase::Open || Previous!=WestLine.Phase)PlaceLocal();
    if(LocalMotor) {
        const bool Near=FVector::DistSquared(P,{GinkgoStreet::LocalRailX,3.,1.})<2600.;
        if(Near && LocalMotor->Sound) {
            const float Power=WestLine.Speed/34.;
            LocalMotor->SetVolumeMultiplier(.065f+.44f*Power);
            LocalMotor->SetPitchMultiplier(.56f+.83f*Power);
            if(!LocalMotor->IsPlaying())LocalMotor->Play();
        } else if(LocalMotor->IsPlaying())LocalMotor->Stop();
    }
    LocalDisplay-=Dt;
    if(Previous==WestLine.Phase && LocalDisplay>0.)return;
    LocalDisplay=.2;
    const FString Status=WestLine.State();
    for(int I=0;I<LocalBoards.Num();++I) {
        const int Stop=I/2;
        const FString Text=WestLine.Open(Stop)?TEXT("BOARD   /   1 - 5    SELECT STOP"):
            WestLine.To==Stop?TEXT("ARRIVING    /    ")+Status:WestLine.Waiting==Stop?TEXT("TRAIN REQUESTED"):TEXT("F   CALL   /   ")+Status;
        auto* Label=LocalBoards[I].Get();
        if(Label->Text.ToString()!=Text)Label->SetText(FText::FromString(Text));
    }
}

void UStationCity::RestoreLocal(int Stop,int Direction)
{
    BuildCity();
    WestLine=FGinkgoLine();WestLine.At=WestLine.To=FMath::Clamp(Stop,0,GinkgoStreet::Stops-1);
    WestLine.Position=WestLine.At;WestLine.Direction=Direction<0?-1:1;
    PlaceLocal();LocalDisplay=-1.;AdvanceLocal(0.);
}
