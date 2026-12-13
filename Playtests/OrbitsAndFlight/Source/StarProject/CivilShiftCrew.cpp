#include "CivilShiftCrew.h"
#include "SurveyArt.h"
#include "ServiceMediumComponent.h"
#include "SurveyScene.h"
#include "SurveySuit.h"
#include "SurveyPort.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
UStaticMeshComponent* WorkPart(AActor& Site,USceneComponent& Base,const TCHAR* Name,const TCHAR* Folder=TEXT("Architecture/ServiceCourt"))
{
    auto* Part=SurveyArt::Attach(Site,Folder,Name);
    if(Part)
    {
        Part->SetMobility(EComponentMobility::Movable);
        Part->AttachToComponent(&Base,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
        Part->SetVisibility(false);Part->SetCullDistance(21500.);
    }
    return Part;
}
}

void UCivilShiftCrew::Install(AActor& Site,ESurveyBody OnBody,FVector LocalFloorM,double Yaw,ECivilWork Work,double Offset,USceneComponent* Frame)
{
    auto* Shift=NewObject<UCivilShiftCrew>(&Site);
    Shift->SetupAttachment(Frame?Frame:Site.GetRootComponent());
    Shift->SetMobility(EComponentMobility::Movable);
    Shift->SetRelativeLocationAndRotation(LocalFloorM*100.,FRotator(0.,Yaw,0.));
    Shift->Body=OnBody;Shift->Task=Work;Shift->Phase=Offset;
    Shift->PrimaryComponentTick.bCanEverTick=true;
    Shift->PrimaryComponentTick.TickInterval=.065f;
    Site.AddInstanceComponent(Shift);Shift->RegisterComponent();
    Shift->Worker=NewObject<USurveySuit>(&Site);
    Shift->Worker->SetupAttachment(Shift);
    // The car travels several metres between distant pose updates.
    if(Work==ECivilWork::Passenger)Shift->Worker->SetAbsolute(false,false,false);
    Shift->Worker->SetVisibility(false);Shift->Worker->SetCullDistance(Work==ECivilWork::Passenger?9900.:21600.);
    Site.AddInstanceComponent(Shift->Worker);Shift->Worker->RegisterComponent();
    if(Work==ECivilWork::Post)Shift->Tray=WorkPart(Site,*Shift,TEXT("PostalTray"),TEXT("Architecture/PromenadeFrontage"));
    if(Work==ECivilWork::Barrow)
    {
        Shift->Barrow=WorkPart(Site,*Shift,TEXT("CourierBarrow"));
        UServiceMediumComponent::AddGlass(Shift->Barrow,OnBody,FVector(-13.,-44.,67.));
        if(Shift->Barrow)Shift->Barrow->SetVisibility(false,true);
        for(auto& Wheel:Shift->Wheels) Wheel=WorkPart(Site,*Shift,TEXT("BarrowWheel"));
    }
}

void UCivilShiftCrew::SetWorking(bool Visible)
{
    if(Visible==bWorking) return;
    bWorking=Visible;Worker->SetVisibility(Visible);
    if(Barrow) Barrow->SetVisibility(Visible,true);
    if(Tray)Tray->SetVisibility(Visible);
    for(auto Wheel:Wheels) if(Wheel) Wheel->SetVisibility(Visible);
    if(Visible) Worker->ResetContacts();
    SetComponentTickInterval(Visible?.05f:.50f);
}

void UCivilShiftCrew::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Type,Tick);
    if(!Worker) return;
    auto* World=GetWorld();
    auto* PC=World->GetFirstPlayerController();
    if(!PC || !PC->PlayerCameraManager) return;
    const auto* Scene=World->GetSubsystem<USurveyScene>();
    Elapsed+=Dt;
    const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
    const double Distance=FVector::Distance(Eye,GetComponentLocation());
    // During a time jump the car can reach the next platform before the
    // camera manager has moved. Use renderer culling for attached passengers.
    SetWorking(Scene->Resident==Body && !GetOwner()->IsHidden() && (Task==ECivilWork::Passenger || Distance<20800.));
    if(!bWorking) return;
    SetComponentTickInterval(Distance<3000.?.0333f:Distance<7500.?.0667f:Distance<21600.?.15f:.48f);
    const FTransform Site=GetComponentTransform();
    const double T=Elapsed+Phase;
    FCrewPose Pose;
    Pose.Dt=Dt;Pose.Grounded=true;Pose.MetalDeck=false;
    Pose.Feet=Site.GetLocation();Pose.Facing=Site.GetRotation();
    const FVector Up=Pose.Facing.GetUpVector();
    if(Task==ECivilWork::Passenger)
    {
        // Rest on the arm pads. The work boots follow the moving floor even
        // as the car banks. The window seat and aisle are separate volumes.
        const ASurveyPort* Port=Cast<ASurveyPort>(GetOwner());
        const double Side=GetRelativeLocation().Y>0.?1.:-1.;
        const double Watch=.5+.5*FMath::Sin(T*.32+.72*FMath::Sin(T*.77));
        const double View=FMath::SmoothStep(.11,.74,Watch);
        const double Moving=Port?FMath::SmoothStep(0.,.035,FMath::Min(Port->TripProgress(),1.-Port->TripProgress())):0.;
        const double Running=Port && Port->CityBound()?1.:-1.;
        Pose.Seat=1.;
        Pose.RestOnSeatArms=true;
        Pose.MetalDeck=true;
        Pose.MovingFrame=true;
        Pose.Reach=1.;
        Pose.LookYaw=Side*FMath::Lerp(-19.,36.+10.*Running,View)-8.*Side*(1.-Moving);
        Pose.LookPitch=-12.+10.*View+3.*FMath::Sin(.47*T);
        Pose.SeatedLean=FVector(1.8+Moving*1.2*Running,Side*View*.72,16.6);
        for(int32 I=0;I<2;++I)
        {
            const double Sign=I==0?-1.:1.;
            Pose.FeetTargets[I]=Site.TransformPosition(FVector(43.+Sign*Side*3.,Sign*15.,0.));
            Pose.HandTargets[I]=Site.TransformPosition(FVector(25.0+Sign*1.4,Sign*34.1,I==0?77.12:75.95));
        }
    }
    else if(Task==ECivilWork::Barrow)
    {
        const double Period=38.,Angle=T*(2.*UE_PI/Period);
        // A closed loading lane lets the porter turn the barrow without stepping backwards through it.
        const double Speed=2.*UE_PI/Period;
        const FVector Local(505.*FMath::Sin(Angle),135.*FMath::Cos(Angle),0.);
        const FVector V(505.*Speed*FMath::Cos(Angle),-135.*Speed*FMath::Sin(Angle),0.);
        Pose.Feet=Site.TransformPosition(Local);
        Pose.Velocity=Site.TransformVectorNoScale(V);
        Pose.Facing=FRotationMatrix::MakeFromXZ(Pose.Velocity,Up).ToQuat();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CourierRoad),true);
        FHitResult Ground;
        if(World->LineTraceSingleByChannel(Ground,Pose.Feet+Up*42.,Pose.Feet-Up*52.,ECC_GameTraceChannel1,Query))
            Pose.Feet=Ground.ImpactPoint;
        const FTransform Feet(Pose.Facing,Pose.Feet);
        const FQuat CartRotation=Pose.Facing*FRotator(-19.,0.,0.).Quaternion();
        const FVector Axle=Feet.TransformPosition(FVector(148.,0.,38.));
        const FTransform Cart(CartRotation,Axle-CartRotation.RotateVector(FVector(0.,0.,39.)));
        if(Barrow) Barrow->SetWorldTransform(Cart);
        WheelAngle=FMath::Fmod(WheelAngle+V.Size()*Dt/37.9,2.*UE_PI);
        for(int I=0;I<2;++I)
        {
            const double Side=I?1.:-1.;
            if(Wheels[I]) Wheels[I]->SetWorldLocationAndRotation(Feet.TransformPosition(FVector(148.,Side*50.,38.)),
                Pose.Facing*FQuat(FVector::YAxisVector,WheelAngle));
            Pose.HandTargets[I]=Cart.TransformPosition(FVector(-117.,Side*31.,67.));
        }
        Pose.Reach=.30;Pose.StandingLean=FVector(4.,0.,0.);
    }
    else if(Task==ECivilWork::Post && Tray)
    {
        // The clerk moves a small reusable mail tray from the sorting position onto the scale,
        // waits for its reading and returns it to the collection side. Both rests are supported.
        const double PhaseS=FMath::Fmod(T,10.);
        const bool Return=PhaseS>=5.;const double Half=Return?PhaseS-5.:PhaseS;
        const double Lift=FMath::SmoothStep(.8,1.38,Half)*(1.-FMath::SmoothStep(3.05,3.67,Half));
        const double Travel=FMath::SmoothStep(1.37,3.08,Half);
        const double Lateral=Return?FMath::Lerp(-28.,28.,Travel):FMath::Lerp(28.,-28.,Travel);
        const FVector Centre(48.,Lateral,84.7+Lift*16.);
        Tray->SetWorldLocationAndRotation(Site.TransformPosition(Centre),Site.GetRotation());
        Pose.LookPitch=-24.+7.*Lift;Pose.LookYaw=.43*Lateral;
        Pose.StandingLean=FVector(4.+Lift*7.,.069*Lateral,0.);
        Pose.Reach=.62+.37*FMath::SmoothStep(.21,.65,Half)*(1.-FMath::SmoothStep(3.69,4.25,Half));
        for(int I=0;I<2;++I)
            Pose.HandTargets[I]=Site.TransformPosition(Centre+FVector(-3.,I?20.5:-20.5,12.8));
    }
    else
    {
        const bool Waiting=Task==ECivilWork::Transit;
        const bool Sorting=Task==ECivilWork::Counter;
        const double Rate=Task==ECivilWork::Lamps?.66:Waiting?.35:Sorting?.94:1.41;
        const double Cycle=.5+.5*FMath::Sin(T*.16+Phase*.43);
        const double Pause=FMath::SmoothStep(.75,.98,Cycle);
        const double Stroke=(.5-.5*FMath::Cos(T*Rate+.38*FMath::Sin(.29*T)))*(1.-.83*Pause);
        Pose.Reach=Waiting?.12+.07*Stroke:.30+.48*Stroke;
        Pose.LookPitch=Waiting?-4.+6.*Cycle:-24.+Pause*18.;
        Pose.LookYaw=(Waiting?22.:9.)*FMath::Sin(T*.52)+Pause*12.;
        const double Height=Task==ECivilWork::Repair?76.:Task==ECivilWork::Counter?87.:Task==ECivilWork::Lamps?89.:126.;
        const double Forward=Task==ECivilWork::Repair?45.:39.;
        Pose.HandTargets[0]=Site.TransformPosition(FVector(Forward-7.,-17.,Height-3.));
        Pose.HandTargets[1]=Site.TransformPosition(FVector(Forward+3.*Stroke,
            12.+7.*Cycle+(Sorting?10.*FMath::Sin(.91*T):0.),Height+8.*Stroke));
        Pose.StandingLean=FVector((Waiting?1.:6.)*Stroke,1.38*FMath::Sin(.57*T),0.);
    }
    Worker->Pose(Pose);
}
