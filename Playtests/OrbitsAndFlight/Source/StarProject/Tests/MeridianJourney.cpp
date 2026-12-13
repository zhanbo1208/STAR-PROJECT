// Unattended input drive of the packaged game. Only the starting flight is
// staged. Touchdown, the pressure hatch, station approaches, crossings and
// the return to the parked launch all run through the player controller.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "CrewTestDrive.h"
#include "FieldworkClip.h"
#include "../SurveyPort.h"
#include "../SurveyScene.h"
#include "../SurveyEphemeris.h"
#include "../SurveySettlement.h"
#include "../SurveyTerrain.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

class FMeridianJourney final : public IAutomationLatentCommand
{
    enum EStage : int32 {Board,Launch,Orbit,Air,Touchdown,Descend,ToStation,Climb,Train,Alight,ToDesk,Assay,Return,ToShip,Complete};
    ASurveyPawn* P;
    ASurveyPort* Port;
    APlayerController* PC;
    FAutomationTestBase& Test;
    UWorld* World;
    TUniquePtr<FCrewTestDrive> Cabin;
    EStage Stage=Board;
    int32 Stop=0,Waypoint=0;
    double Entered=0.,Start=0.,Settled=-1.,NextLog=0.,Duration=0.,OldDelta=0.;
    double PeakSpeed=0.;
    bool Fast=false,Record=false,Fixed=false,OldHud=true,Abort=false,Fine=false,Pending=false;
    FString Folder,Encoder,Trace,Frames,Error;
    FFieldworkClip Clip;
    FDelegateHandle Hook;
    TArray<FKey> Held;
    TArray<FVector> Points;
    const TCHAR* Name() const
    {
        static constexpr const TCHAR* Names[]={TEXT("boarding"),TEXT("pilot"),TEXT("orbit"),TEXT("approach"),TEXT("touchdown"),
            TEXT("downstairs"),TEXT("walktoport"),TEXT("platform"),TEXT("express"),TEXT("exittrain"),
            TEXT("civic"),TEXT("assay"),TEXT("return"),TEXT("hangar"),TEXT("parked")};
        return Names[int32(Stage)];
    }
    FVector At(double X,double Y,double Z=0.) const
    {return Port->GetActorTransform().TransformPosition(FVector(X,Y,Z)*100.);}
    FVector Here() const
    {return Port->GetActorTransform().InverseTransformPosition(P->GetActorLocation())*.01;}
    FVector Local(FVector V) const
    {return Port->GetActorTransform().InverseTransformPosition(V)*.01;}
    void Key(FKey K,bool Down)
    {
        if(Down==Held.Contains(K))return;
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
        if(Down)Held.Add(K);else Held.Remove(K);
    }
    void Release(){while(Held.Num())Key(Held.Last(),false);}
    void Fail(const FString& Reason)
    {
        if(Abort)return;
        Error=FString::Printf(TEXT("%s: %s, at %s, point %d, time %.2f, travel %.3f"),
            Name(),*Reason,*Here().ToString(),Waypoint,Duration,Port->TripProgress());
        Abort=true;
        Test.AddError(Error);
    }
    void Go(EStage Next)
    {
        Release();
        Stage=Next;
        Entered=World->GetTimeSeconds();
        Duration=0.;
        NextLog=0.;
        Waypoint=0;
        Points.Reset();
        UE_LOG(LogTemp,Display,TEXT("Journey %s station %d sim %.3f port %s hatch %.3f foot %.3f"),
            Name(),Stop,Entered-Start,*Here().ToString(),P->Crew.Hatch,P->Crew.Stair);
    }
    void Turn(FVector Aim,double TargetPitch=0.)
    {
        const FVector Up=P->IsOnExpress()?Port->CarFrame().GetUnitAxis(EAxis::Z):
            SurveySystem::LocalCm(P->BodyFrame,P->GetActorLocation(),World).GetSafeNormal();
        const FVector NewAim=FVector::VectorPlaneProject(Aim,Up).GetSafeNormal();
        const FVector Curr=FVector::VectorPlaneProject(P->Heading,Up).GetSafeNormal();
        const double Yaw=FMath::RadiansToDegrees(FMath::Atan2((Curr^NewAim)|Up,Curr|NewAim));
        const double Step=World->GetDeltaSeconds()*126.;
        P->Heading=Curr.RotateAngleAxis(FMath::Clamp(Yaw,-Step,Step),Up);
        P->Pitch=FMath::FInterpConstantTo(P->Pitch,TargetPitch,double(World->GetDeltaSeconds()),65.);
    }
    bool Walk(const FVector& Target,double Tol=.34,bool Brisk=false)
    {
        FVector Delta=Target-P->GetActorLocation();
        Delta=FVector::VectorPlaneProject(Delta,Port->GetActorUpVector());
        const double Gap=Delta.Size()*.01;
        Turn(Delta,-7.);
        const bool Press=Gap>Tol && P->Heading.Dot(Delta.GetSafeNormal())>.911;
        Key(EKeys::W,Press);
        Key(EKeys::LeftShift,Brisk && Press && Gap>4.);
        return Gap<=Tol;
    }
    void Follow(EStage Next)
    {
        if(Points.IsValidIndex(Waypoint))
        {
            const FVector Dest=Port->GetActorTransform().TransformPosition(Points[Waypoint]*100.);
            const double Distance=Waypoint+1==Points.Num()?.27:.55;
            if(Walk(Dest,Distance,true))++Waypoint;
        }
        else Go(Next);
    }
    void LookAtDesk(){Turn(P->Exchange->GetActorTransform().TransformPosition(FVector(39.,250.,156.))-P->GetActorLocation(),-9.);}
    void Picture(int32 W,int32 H,const TArray<FColor>& Image)
    {
        if(!Pending)return;
        Pending=false;
        if(W!=1920 || H!=1080 || Image.Num()!=W*H || !Clip.Push(Image))
            Fail(TEXT("Video pipeline rejected a gameplay frame"));
    }
    bool Document() const;
    void Log(bool Capture);
    void Flight();
    void Ground();
    void Rail();
public:
    FMeridianJourney(ASurveyPawn* Pilot,ASurveyPort* Station,FAutomationTestBase& Owner,const FString& Dest)
        :P(Pilot),Port(Station),PC(CastChecked<APlayerController>(Pilot->GetController())),Test(Owner),
         World(Pilot->GetWorld()),Folder(Dest){}
    bool Begin();
    bool Update() override;
    bool Finish();
};

bool FMeridianJourney::Begin()
{
    IFileManager::Get().MakeDirectory(*Folder,true);
    if(!P->Exchange || !P->Ship || !P->Camera || !PC->GetHUD())return false;
    const TCHAR* Args=FCommandLine::Get();
    Fast=FParse::Param(Args,TEXT("JourneyFast"));
    Record=FParse::Value(Args,TEXT("JourneyEncoder="),Encoder);
    if(Record && !Clip.Begin(Encoder,Folder/TEXT("Crossing.mp4"),1920,1080))return false;
    Fixed=FApp::UseFixedTimeStep();OldDelta=FApp::GetFixedDeltaTime();
    FApp::SetFixedDeltaTime(1./24.);
    FApp::SetUseFixedTimeStep(true);
    OldHud=PC->GetHUD()->bShowHUD;PC->GetHUD()->bShowHUD=false;
    if(Record)Hook=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FMeridianJourney::Picture);
    auto* Arrival=NewObject<USurveyJournal>();
    Arrival->Version=USurveyJournal::CurrentVersion;
    Arrival->Pilot=FSurveyFix::At(At(1.85,-5.25,2.08));
    Arrival->Vessel=FSurveyFix::At(At(7.75,0.,2.53));
    Arrival->ShipForward=Port->GetActorForwardVector();
    Arrival->Forward=Arrival->ShipForward;
    Arrival->bTrainRecorded=true;
    Arrival->TrainProgress=1.;
    if(FParse::Param(Args,TEXT("JourneyThreshold")))
    {
        const FTransform Site=P->Exchange->GetActorTransform();
        FString Fields=TEXT("x,y,z,object,component,index,nz\n");
        FCollisionQueryParams Q(SCENE_QUERY_STAT(JourneyThreshold),false,P->Ship.Get());
        for(double X:{-3.3,-2.45,-1.6,-.9,0.,.9,1.6,2.45,3.3})
            for(int I=-140;I<=5;++I)
            {
                FHitResult R;
                const FVector V=Site.TransformPosition(FVector(100.*X,10.*I,255.));
                if(World->LineTraceSingleByChannel(R,V,V-Site.GetUnitAxis(EAxis::Z)*460.,ECC_GameTraceChannel1,Q))
                    Fields+=FString::Printf(TEXT("%.2f,%.2f,%.4f,%s,%s,%d,%.4f\n"),
                        X,.1*I,Site.InverseTransformPosition(R.ImpactPoint).Z*.01,
                        *GetNameSafe(R.GetActor()),*GetNameSafe(R.GetComponent()),R.Item,R.ImpactNormal.Dot(Site.GetUnitAxis(EAxis::Z)));
            }
        FFileHelper::SaveStringToFile(Fields,*(Folder/TEXT("section.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    if(FParse::Param(Args,TEXT("JourneyCivic")))
    {
        Arrival->Pilot=FSurveyFix::At(Port->StationExit(true),ESurveyBody::Meridian,World);
        Arrival->bTrainCityBound=true;
        Stage=ToDesk;
    }
    if(!P->RestoreCheckpoint(Arrival))Fail(TEXT("Unable to stage departure"));
    Cabin=MakeUnique<FCrewTestDrive>(Test,P,true);
    Start=Entered=World->GetTimeSeconds();
    Frames=Trace=TEXT("frame,sim_s,leg,origin,port_x,port_y,port_z,speed_ms,clearance,gear,stair,hatch,seat,ride,trip,eye_x,eye_y,eye_z,pitch,yaw,roll,hfov,desk\n");
    return true;
}

bool FMeridianJourney::Document() const
{
    switch(Stage)
    {
        case Board:return Duration<12.;
        case Launch:return true;
        case Orbit:return Duration>.2;
        case Air:
        {
            const double East=Here().X;
            return Duration<5.5 || (East>14100. && East<15700.) || (East>8250. && East<9100.) ||
                   (East>2980. && East<3600.) || (East>400. && East<700.) ||
                   (East<45. && P->HullClearanceM()<15.);
        }
        case Touchdown:return true;
        case Descend:return Duration<13.;
        case ToStation:return Duration<4.5 || (Here().X>46. && Here().X<55.);
        case Climb:return true;
        case Train:
        {
            const double T=Port->TripProgress();
            return T<.011 || (T>.159 && T<.169) || (T>.528 && T<.539) || (T>.794 && T<.804) || T>.988;
        }
        case Alight:return Duration<3.8;
        case ToDesk:return Duration<2.2 || Waypoint>=3;
        case Assay:return true;
        case Return:return Duration<3.;
        case ToShip:return Waypoint>=2;
        case Complete:return Duration<2.5;
    }
    return false;
}
void FMeridianJourney::Log(bool Capture)
{
    const double Time=World->GetTimeSeconds()-Start;
    if(!Capture && Time<NextLog)return;
    const FVector LocalP=Here();
    const FVector Eye=Local(P->Camera->GetComponentLocation());
    const FRotator Dir=Port->GetActorTransform().InverseTransformRotation(P->Camera->GetComponentQuat()).Rotator();
    const FString Sample=FString::Printf(TEXT("%d,%.4f,%s,%d,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%.6f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.3f,%d\n"),
        Capture?Clip.Count:-1,Time,Name(),Stop,LocalP.X,LocalP.Y,LocalP.Z,P->GetSystemFlight().VelocityMS.Size(),
        P->bFlying?P->HullClearanceM():0.,P->Ship->Hardware.Gear,P->Crew.Stair,P->Crew.Hatch,P->Crew.Seat,
        int(P->IsOnExpress()),Port->TripProgress(),Eye.X,Eye.Y,Eye.Z,Dir.Pitch,Dir.Yaw,Dir.Roll,P->Camera->FieldOfView,
        int(P->NearbyDesk()==P->Exchange));
    if(Capture)Frames+=Sample;
    if(Time>=NextLog){NextLog=Time+(Stage==Train?.82:.176);Trace+=Sample;}
}
bool FMeridianJourney::Finish()
{
    Release();
    if(Hook.IsValid())UGameViewportClient::OnScreenshotCaptured().Remove(Hook);
    PC->GetHUD()->bShowHUD=OldHud;
    FApp::SetFixedDeltaTime(OldDelta);FApp::SetUseFixedTimeStep(Fixed);
    if(Record)
    {
        if(!Clip.Finish())Fail(TEXT("Encoder error"));
        FFileHelper::SaveStringToFile(Frames,*(Folder/TEXT("frames.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    FFileHelper::SaveStringToFile(Trace,*(Folder/TEXT("drive.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    if(!Abort)
    {
        Test.TestTrue(TEXT("Round trip ends outside the original survey launch"),Stage==Complete && !P->IsFlying() && !P->IsOnExpress());
        Test.TestTrue(TEXT("Return to the parked craft"),FVector::Distance(P->Ship->GetActorLocation(),P->GetActorLocation())<1630.);
        Test.AddInfo(FString::Printf(TEXT("Journey at stand, %.1f sim seconds, %.2f m/s peak flight, %d recorded frames, full express %d"),
            World->GetTimeSeconds()-Start,PeakSpeed,Clip.Count,int(!Fast)));
    }
    return true;
}

void FMeridianJourney::Flight()
{
    if(Stage==Board || Stage==Descend)
    {
        if(Cabin->Update())
        {
            if(Stage==Board)
            {
                if(!P->IsFlying()){Fail(TEXT("Seat handover failed"));return;}
                Go(Launch);
            }
            else
            {
                if(P->IsFlying() || P->Crew.Place!=ECrewPlace::Ground){Fail(TEXT("Stair exit failed"));return;}
                Go(ToStation);
            }
        }
        return;
    }
    if(Stage==Launch)
    {
        const double Height=P->HullClearanceM();
        Key(EKeys::F1,!P->PilotLog.bChase && Duration>.7);
        Key(EKeys::SpaceBar,Duration>.93 && Height<27.);
        Key(EKeys::G,Height>13. && P->Ship->Hardware.bGearDown);
        if(Height<21. || P->Ship->Hardware.Gear>.01)return;
        const auto Id=ESurveyBody::Meridian;
        const auto& Body=SurveyEphemeris::Body(Id);
        const FVector Up=SurveySystem::LocalCm(Id,At(152000.,1500.),World).GetSafeNormal();
        const FQuat Frame=FRotationMatrix::MakeFromZX(Up,-Port->GetActorForwardVector()).ToQuat();
        const double Radius=Body.RadiusM+350000.;
        const FVector Seed=SurveySystem::StageCentreM(Id,World)+Up*Radius;
        const FVector Spin=FVector::ZAxisVector*(2.*UE_DOUBLE_PI/Body.PeriodS);
        const FVector Circular=Frame.GetForwardVector()*FMath::Sqrt(Body.Mu/Radius);
        // The isolated departure fixture supplies only the initial orbit.
        // The ship then coasts, plots a survey fix and flies the full descent.
        P->Ship->StopFlightBody();
        P->SetActorLocationAndRotation(Seed*100.,Frame);
        P->Ship->SetActorLocationAndRotation(Seed*100.,Frame);
        P->SystemFlight.PositionM=Seed;
        P->SystemFlight.VelocityMS=Circular-FVector::CrossProduct(Spin,Up*Radius);
        P->Heading=Frame.GetForwardVector();
        P->SystemFlight.CabinUp=P->PilotLog.HullUp=Up;
        P->PilotLog.Spin=FVector::ZeroVector;
        P->PilotLog.Throttle=0.;
        FSurveyMark Fix;
        Fix.Fix=FSurveyFix::At(At(18400.,-430.),Id,World);
        P->SelectSystemCourse(Id,P->Marks.Add(Fix));
        Go(Orbit);
        return;
    }
    if(Stage==Orbit)
    {
        if(P->SystemFlight.bArrived && !P->SystemFlight.InTransfer())
        {
            Test.TestTrue(TEXT("Crossing the civic fringe after cruise"),Here().X>17500. && Here().X<19500.);
            Go(Air);
            return;
        }
        Key(EKeys::J,Duration>3.2 && P->SystemFlight.Drive==ESurveyDrive::Coast);
        return;
    }
    if(Stage==Touchdown)
    {
        if(Duration<1.23)return;
        if(!P->Ship->GearSupported() || !P->CanLeavePilotSeat())
        {
            if(Duration>6.)Fail(TEXT("Pilot seat remains locked on the apron"));
            return;
        }
        if(P->PilotLog.bChase){Key(EKeys::F1,true);return;}
        Cabin=MakeUnique<FCrewTestDrive>(Test,P,false);
        Go(Descend);
        return;
    }
    const FVector Pos=P->GetActorLocation();
    const FVector Up=SurveySystem::LocalCm(P->BodyFrame,Pos,World).GetSafeNormal();
    const FVector Delta=FVector::VectorPlaneProject(Port->PadPosition(0)-Pos,Up)*.01;
    const double Gap=Delta.Size(),H=P->HullClearanceM();
    const FVector V=P->GetSystemFlight().VelocityMS;
    const FVector Horizontal=FVector::VectorPlaneProject(V,Up);
    const double Speed=Horizontal.Size();
    PeakSpeed=FMath::Max(PeakSpeed,Speed);
    if(Gap<75.)Fine=true;
    if(Fine && Gap<4.5 && H<.15 && V.Size()<.55 && P->Ship->GearSupported())
    {
        if(Settled<0.)Settled=Duration;
        if(Duration-Settled>.33)
        {
            Test.AddInfo(FString::Printf(TEXT("Journey touchdown gap %.2f m, height %.3f, speed %.3f, gear %.3f"),
                Gap,H,V.Size(),P->Ship->Hardware.Gear));
            Go(Touchdown);
            return;
        }
    }
    else Settled=-1.;
    if(Duration>248.){Fail(TEXT("Approach failed to reach the primary stand"));return;}
    const FVector Forward=P->GetActorForwardVector(),Right=P->GetActorRightVector();
    const FVector Spin=P->Ship->AngularVelocity();
    const FVector To=Delta-Horizontal*(Fine?.55:1.7);
    const double F=To.Dot(Forward),R=To.Dot(Right);
    const double Bearing=FMath::RadiansToDegrees(FMath::Atan2(R,F));
    const double HeadingError=FMath::UnwindDegrees(Bearing-FMath::RadiansToDegrees(Spin.Dot(Up))*.21);
    const double TargetH=Fine?(Gap>3.?FMath::Clamp(Gap*.15,3.,12.):-1.):FMath::Clamp(Gap*.058+6.,6.,1050.);
    const double Descent=FMath::Clamp((TargetH-H)*.38,-32.,15.);
    const double TargetPitch=Fine?0.:FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Descent,FMath::Max(42.,Speed)))+1.1,-20.,14.);
    const double Pitch=FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Forward.Dot(Up),-1.,1.)));
    const double PitchError=TargetPitch-Pitch+FMath::RadiansToDegrees(Spin.Dot(Right))*.21;
    const double TargetSpeed=FMath::Min(210.,FMath::Sqrt(18.*FMath::Max(0.,Gap-28.)));
    const bool OffCourse=FMath::Abs(Bearing)>38.;
    const bool Slow=OffCourse || Speed>TargetSpeed+3.;
    Key(EKeys::LeftAlt,Fine);
    Key(EKeys::Q,!Fine && HeadingError< -1.8);Key(EKeys::E,!Fine && HeadingError>1.8);
    Key(EKeys::W,Fine?F>1.:PitchError< -1.4);Key(EKeys::S,Fine?F< -1.:PitchError>1.4);
    Key(EKeys::A,Fine && R< -1.);Key(EKeys::D,Fine && R>1.);
    Key(EKeys::Up,Fine && PitchError>1.);Key(EKeys::Down,Fine && PitchError< -1.);
    Key(EKeys::X,!Fine && Slow);
    Key(EKeys::LeftControl,Fine?H>TargetH+.15:Slow);
    Key(EKeys::SpaceBar,Fine?H<TargetH-.75:H<18. && P->VerticalSpeed<1.);
    Key(EKeys::LeftShift,!Fine && !OffCourse && Speed<TargetSpeed-3.);
    Key(EKeys::G,Fine && !P->Ship->Hardware.bGearDown);
}

void FMeridianJourney::Ground()
{
    const double A=ASurveyPort::AirportStation,C=ASurveyPort::CityStation;
    const FVector Desk=Local(P->Exchange->ServicePoint());
    if(Stage==ToDesk)Key(EKeys::F1,P->Crew.bShoulder);
    switch(Stage)
    {
        case ToStation:
            Key(EKeys::F1,Duration>1.2 && P->Crew.bShoulder);
            if(!Points.Num())
                Points={{12.,-4.2,0.},{15.,1.,0.},{27.,7.,0.},{45.,7.,0.},{A,7.,0.},{A,5.81,0.}};
            Follow(Climb);
            break;
        case ToDesk:
            if(!Points.Num())
                Points={{C,7.,0.},{C+30.,7.,0.},{Desk.X+1.72,8.,0.},{Desk.X+1.72,Desk.Y-9.,0.},{Desk.X+1.72,Desk.Y-1.36,0.},Desk};
            Follow(Assay);
            break;
        case Assay:
            LookAtDesk();
            if(Duration>1.25 && P->NearbyDesk()!=P->Exchange)
            {
                Fail(TEXT("Sample clerk is out of reach"));
                return;
            }
            if(Duration>4.)
            {
                Stop=1;
                Go(Return);
            }
            break;
        case Return:
            if(!Points.Num())
                Points={{Desk.X+1.72,Desk.Y-1.36,0.},{Desk.X+1.72,Desk.Y-9.,0.},{Desk.X+1.72,8.,0.},{C+30.,7.,0.},{C,7.,0.},{C,5.81,0.}};
            Follow(Climb);
            break;
        case ToShip:
            if(!Points.Num())
                Points={{A,7.,0.},{A-34.,7.,0.},{22.,5.6,0.},Local(P->Ship->GetActorLocation())+FVector(11.,7.,0.)};
            Follow(Complete);
            break;
        case Complete:
            Turn(P->Ship->GetActorLocation()-P->GetActorLocation(),3.);
            break;
        default:Fail(TEXT("Unexpected ground step"));break;
    }
}

void FMeridianJourney::Rail()
{
    const FTransform Frame=Port->CarFrame();
    const double X=Stop==0?ASurveyPort::CityStation:ASurveyPort::AirportStation;
    if(Stage==Climb)
    {
        if(P->IsOnExpress())
        {
            if(!Port->IsMoving() || Port->CityBound()!=(Stop==0)){Fail(TEXT("Wrong direction on express"));return;}
            Go(Train);
            return;
        }
        if(P->TrainStep>=0.)
        {
            Release();
            Turn(-Frame.GetUnitAxis(EAxis::Y),-6.);
            return;
        }
        if(Port->AtCarDoor(P->GetActorLocation()) && Port->NearbyStation(P->GetActorLocation())==Stop)
        {
            Key(EKeys::W,false);
            Key(EKeys::F,!Held.Contains(EKeys::F));
            return;
        }
        Walk(Frame.TransformPosition(FVector(0.,163.,317.)),.17);
        Key(EKeys::LeftShift,Here().Y>2.66 && Held.Contains(EKeys::W));
        return;
    }
    if(Stage==Train)
    {
        if(!P->IsOnExpress()){Fail(TEXT("Passenger lost on trip"));return;}
        if(!Port->IsMoving()){Go(Alight);return;}
        const double T=Port->TripProgress();
        // Move away from the closing leaves, turn toward the saloon and
        // watch the ground pass through the long window from one bay in.
        const FVector Feet=P->Crew.DeckFeet;
        const FVector Mark=Frame.TransformPosition(FVector(241.,-39.,307.));
        if(T>.939)
        {
            if(FVector::Dist2D(Feet,FVector(0.,68.,0.))>24.)
                Walk(Frame.TransformPosition(FVector(0.,68.,307.)),.19);
            else
            {
                Key(EKeys::W,false);
                Turn(Frame.GetUnitAxis(EAxis::Y),-5.);
            }
        }
        else if(T<.052 && (Feet.Y>10. || Feet.X<215.))
        {
            Walk(Mark,.20);
        }
        else
        {
            Key(EKeys::W,false);
            const double Look=FMath::SmoothStep(.74,.91,T);
            Turn(Frame.TransformVectorNoScale(FVector(.47-1.08*Look,-1.,0.)),-6.);
        }
        if(Fast && T>.105) Key(EKeys::Enter,true);
        if(Duration>ASurveyPort::TripSeconds+7.)Fail(TEXT("Express did not arrive"));
        return;
    }
    if(P->IsOnExpress())
    {
        if(FMath::Abs(P->Crew.DeckFeet.X)>65.)
            Walk(Frame.TransformPosition(FVector(0.,61.,307.)),.23);
        else Walk(At(X,7.),.32);
        return;
    }
    if(Port->NearbyStation(P->GetActorLocation())!=1-Stop){Fail(TEXT("Missing destination platform"));return;}
    Go(Stop==0?ToDesk:ToShip);
}

bool FMeridianJourney::Update()
{
    if(Abort)return Finish();
    if(Pending)return false;
    Duration=World->GetTimeSeconds()-Entered;
    if(Stage!=Air && Stage!=Train && Duration>60.)
    {
        Fail(TEXT("Time limit for local movement"));
        return Finish();
    }
    if(Stage<=Descend) Flight();
    else if(Stage>=Climb && Stage<=Alight)Rail();
    else Ground();
    if(!Record && Stage==ToStation && FParse::Param(FCommandLine::Get(),TEXT("JourneyApproach")))
    {
        Test.AddInfo(TEXT("Landing inspection reached the apron"));
        Release();
        FApp::SetFixedDeltaTime(OldDelta);FApp::SetUseFixedTimeStep(Fixed);
        PC->GetHUD()->bShowHUD=OldHud;
        FFileHelper::SaveStringToFile(Trace,*(Folder/TEXT("drive.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        return true;
    }
    if(Abort || (Stage==Complete && Duration>2.6))return Finish();
    const bool Save=Record && Document();
    Log(Save);
    if(Save)
    {
        Pending=true;
        FScreenshotRequest::RequestScreenshot(false);
    }
    return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFieldworkCrossing,"StarProject.Art.MeridianJourney",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFieldworkCrossing::RunTest(const FString&)
{
    FString Folder;
    if(!FParse::Value(FCommandLine::Get(),TEXT("JourneyDir="),Folder))return true;
    auto* View=GEngine->GameViewport.Get();
    auto* PC=View?View->GetWorld()->GetFirstPlayerController():nullptr;
    auto* Pawn=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Player available"),Pawn))return false;
    TActorIterator<ASurveyPort> Port(View->GetWorld());
    if(!Port){AddError(TEXT("No port"));return false;}
    auto Drive=MakeShared<FMeridianJourney>(Pawn,*Port,*this,FPaths::ConvertRelativePathToFull(Folder));
    if(!Drive->Begin()){AddError(TEXT("Cannot start crossing"));return false;}
    FAutomationTestFramework::Get().EnqueueLatentCommand(Drive);
    return true;
}
#endif
