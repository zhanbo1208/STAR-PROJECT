#include "Misc/AutomationTest.h"
#include "StationLockWalk.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../StationResidence.h"
#include "../GinkgoStreet.h"
#include "../GinkgoExchange.h"
#include "../StationCity.h"
#include "../SurveyMode.h"
#include "../SurveyOrbitalStation.h"
#include "SurveyTestUI.h"
#include "StationTestAudio.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Widgets/SWindow.h"

namespace
{
using namespace StationLife;
enum class EUpperVisit { None, Tea, Sky };
enum class EWalk { Sign, Go, Aisle, Fitting, Stand, Eat, LookOut, Lift, Finish, Train, YardWalk, Sight, Atlas, WaitJob, Inventory, StreetStep, StreetCheck, LocalWalk, LocalRide, LocalWait, LocalCall, LocalSave, Ramp, Wing, Garden, ExchangeEnd, Hop };
struct FStop { EWalk Op; FString Label; FVector At; bool Approach; };
class FStationLifeWalk final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    ASurveyPawn& Pawn;
    ASurveyOrbitalStation& S;
    UStationResidence& R;
    APlayerController& PC;
    TArray<FStop> Route;
    int Leg=0,Phase=0,Zone=0,Frame=0;
    int ChartBefore=0;
    bool Walking=false,F=false,E=false,Film,HUD,Initial=true,DidSave=false,CityRoute=false;
    FStationTestAudio Audio;
    double Age=0.,Dt=0.,Time=0.,MarkTime=0.,StartSpin=0.;
    FTransform Fixed;
    FVector SeatEye=FVector::ZeroVector,LastAttempt=FVector::ZeroVector;
    FString Dir,Still,Marks=TEXT("frame,seconds,zone,action\n");
    FString FrameTimes=TEXT("frame,wall_seconds\n");
    FDelegateHandle Hook;
    void Key(FKey K,bool Down) {
        if(PC.IsInputKeyDown(K)!=Down)PC.InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.:0.));
    }
    bool Steer(FVector At,bool Walk,bool Direction=false) {
        const FVector Delta=Direction?At:At-Pawn.GetActorLocation();
        const auto Body=Pawn.GetActorQuat().UnrotateVector(Delta),View=PC.PlayerCameraManager->GetCameraRotation().UnrotateVector(Delta);
        const double Yaw=FMath::RadiansToDegrees(FMath::Atan2(Body.Y,Body.X));
        const double Pitch=FMath::RadiansToDegrees(FMath::Atan2(View.Z,View.Size2D()));
        auto Mouse=[&](FKey K,double V){PC.InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Axis,
            FMath::Clamp(V*.40,-120.*Dt,120.*Dt)/(.07*.16),1));};
        if(Walk && Body.Size2D()<22.)return true;
        Mouse(EKeys::MouseX,Yaw);Mouse(EKeys::MouseY,Pitch);
        if(!Walk)return FMath::Abs(Yaw)<1.2 && FMath::Abs(Pitch)<1.4;
        Walking=FMath::Abs(Yaw)<17.;LastAttempt=At;return false;
    }
    FTransform FrameOfZone() const {return Zone?S.WheelFrame():Fixed;}
    FTransform Deck() const {return MeridianHabitat::DeckFrame(0.,Zone==1?0.:180.)*S.WheelFrame();}
    FVector DeckAt(FVector M) const {return Deck().TransformPosition(M*100.);}
    FVector Lobby(int Stop,double X,double Y) const {
        return S.LandingFrame(Stop).TransformPosition(FVector(X,Y,1.75)*100.);
    }
    void Append(EWalk Operation,FString Text={},FVector P=FVector::ZeroVector,bool Approach=true) {
        Route.Add({Operation,MoveTemp(Text),P,Approach});
    }
    void Aisle() {Append(EWalk::Aisle);}
    void Go(double X,double Y) {Append(EWalk::Go,{},FVector(X,Y,1.75));}
    void Visit(const TCHAR* Id,bool UseApproach=true) {Append(EWalk::Fitting,Id,{},UseApproach);}
    void Sign(const TCHAR* Caption){Append(EWalk::Sign,Caption);}
    void Ride(int To){Append(EWalk::Lift,FString::FromInt(To));}
    void Rail(int To){Append(EWalk::Train,FString::FromInt(To));}
    void Yard(double X,double Y){Append(EWalk::YardWalk,{},FVector(X,Y,1.75));}
    void Look(const TCHAR* Name,FVector Target){Append(EWalk::Sight,Name,Target);}
    FKey RouteKey;
    FVector WatchEye;
    FQuat WatchAim;
    double Drift=0.,Turn=0.;
    int Samples=0;
    bool Exchange=false,WatchCrossline=false;
    int Crossings=0,WestCrossings=0,PreviousRegion=INDEX_NONE;
    FVector LastWheel,LastLocal;
    double DoorRise=0.,DoorTravel=0.,StationGap=0.;
    double MaxStairError=0.;
    int StairSamples=0;
    void PlanGarden(bool Tea) {
        Zone=1;
        auto Walk=[&](double X,double Y,double H=0.){
            Append(EWalk::Garden,Tea?TEXT("Tea"):TEXT("Sky"),FVector(X,Y,H+1.75));
        };
        if(Tea) {
            Walk(7.91,-21.25);Walk(15.84,-21.25);Walk(15.84,-18.61);
            Walk(15.84,-11.79,2.975);Walk(15.84,-4.17,5.95);
            Walk(18.009,-4.17,5.95);Walk(18.009,-9.883,5.95);
            Walk(18.942,-9.883,5.95);Walk(18.009,-9.883,5.95);
            Walk(18.009,-18.16,5.95);Walk(6.81,-18.16,5.95);
            Walk(18.009,-18.16,5.95);Walk(18.009,-4.17,5.95);
            Walk(15.84,-4.17,5.95);Walk(15.84,-11.79,2.975);
            Walk(15.84,-18.61);Walk(15.84,-21.25);Walk(7.91,-21.25);
        } else {
            Walk(-3.68,.63);Walk(-3.68,3.867);
            Walk(-3.68,10.305,2.66);Walk(-3.68,16.935,5.32);
            Walk(-8.542,16.935,5.32);Walk(-8.542,13.28,5.32);
            Walk(-7.86,13.28,5.32);Walk(-8.542,13.28,5.32);Walk(-8.542,5.97,5.32);
            Walk(-8.542,13.28,5.32);Walk(-8.542,20.59,5.32);Walk(-8.542,16.935,5.32);
            Walk(-3.68,16.935,5.32);Walk(-3.68,10.305,2.66);Walk(-3.68,3.815);Walk(-3.68,.63);
            Walk(-5.612,.63);Walk(-5.612,22.48);Walk(-5.612,.63);
        }
    }
    bool WalkGarden(const FStop& Step) {
        const bool Tea=Step.Label==TEXT("Tea");
        const FTransform Base=(Tea?GinkgoStreet::Frame(2):MeridianCity::RailFrame(0.))*S.WheelFrame();
        const FVector Eye=Base.InverseTransformPosition(Pawn.GetActorLocation())*.01;
        // Measure both flights in the moving frame, including the downhill transition
        // between the landing and the next flight. A flat sample at each end catches drops.
        const double Run=Tea?5.44:5.04,Rest=Tea?1.5:1.42,Half=Tea?2.975:2.66;
        const double D=Eye.Y-(Tea?-17.98:4.555);
        if(FMath::Abs(Step.At.X-(Tea?15.84:-3.68))<.01 && FMath::Abs(Eye.X-Step.At.X)<.59 && D>=-.25 && D<=2*Run+Rest+.25) {
            const double Target=Half*(FMath::Clamp(D/Run,0.,1.)+FMath::Clamp((D-Run-Rest)/Run,0.,1.));
            MaxStairError=FMath::Max(MaxStairError,FMath::Abs(Eye.Z-1.75-Target)*100.);
            ++StairSamples;
        }
        if(!Steer(Base.TransformPosition(Step.At*100.),true))return false;
        const FString At=FString::Printf(TEXT("%s %s"),*Step.Label,*Eye.ToString());
        Test.TestTrue(At,Pawn.StationRegion()==1 && FMath::Abs(Eye.Z-Step.At.Z)<(Tea && Eye.Y< -19.?.24:.05));
        if(Leg==Route.Num()-1) {
            Test.AddInfo(FString::Printf(TEXT("%s returned to concourse, %d samples, peak stair error %.3f cm"),
                *Step.Label,StairSamples,MaxStairError));
            Test.TestTrue(TEXT("Continuous support through ascent and descent"),StairSamples>35 && MaxStairError<3.);
        }
        return true;
    }
    bool FreightTrip=false;
    double JumpStart=0.,PeakHeight=0.;
    void PlanExchange(bool FromGarden=false) {
        using namespace GinkgoStreet;
        namespace Link=GinkgoExchange;
        if(!FromGarden)Zone=1;
        auto Street=[&](double X,double Y){Append(EWalk::StreetStep,{},FVector(X,Y,1.75));};
        auto Walk=[&](double X,double Y,int Stop=0){Append(EWalk::LocalWalk,FString::FromInt(Stop),FVector(X,Y,1.75));};
        auto Ramp=[&](double Y,FString Label={}) {
            Append(EWalk::Ramp,Label,FVector(Link::X,Y,Link::Floor(Y)+1.75));
        };
        auto Wing=[&](int Stop) {
            if(!FParse::Param(FCommandLine::Get(),TEXT("TideportWalk")))return;
            for(double Y:{0.,4.,13.,22.4,4.,0.})
                Append(EWalk::Wing,FString::FromInt(Stop),FVector(Stop==1?-5.612:-4.84,Y,1.75));
        };
        auto Passage=[&](bool East) {
            for(int N=0;N<4;++N) {
                const double F=(East?N+1:3-N)*.25;
                Walk(FMath::Lerp(22.36,LinkEnd+LinkHalf,F),CrossingY);
            }
        };
        auto LocalReturn=[&](bool First) {
            // Change ends at L02 via the open platform. Board a different
            // car in each direction, without resetting the train or player.
            const double Other=SecondCarY-DoorOffset;
            const double Out=First?CommonsY:Other,Back=First?Other:CommonsY;
            Walk(13.23,Out);Walk(14.61,Out);Walk(LocalRailX,Out,-1);
            if(First)Visit(TEXT("LOCAL/01/R08"));
            Append(EWalk::LocalRide,TEXT("1"));Append(EWalk::LocalWait,TEXT("1"));
            if(First){Append(EWalk::Stand);Walk(LocalRailX,Out,-1);}
            Walk(13.23,Out,1);Walk(13.23,Back,1);
            Walk(14.61,Back,1);Walk(LocalRailX,Back,-1);
            Append(EWalk::LocalRide,TEXT("0"));Append(EWalk::LocalWait,TEXT("0"));
            Walk(13.23,Back);
        };
        if(FromGarden) {
            Ramp(0.);Ramp(-4.5,TEXT("Ramp-down"));Ramp(Link::Bend().Y);
            Passage(false);Walk(12.44,CrossingY);Walk(12.44,CommonsY);
            Append(EWalk::LocalCall,TEXT("0"));
            LocalReturn(true);
            Walk(12.44,CrossingY);Walk(22.36,CrossingY);Passage(true);
            Ramp(-22.,TEXT("Ramp-up"));Ramp(-5.);Ramp(0.,TEXT("Platform-A"));
            return;
        }
        Street(11.97,-21.);Street(11.97,-25.2);Street(14.2,-25.2);
        Walk(22.36,-25.2);Walk(22.36,CrossingY);Walk(12.44,CrossingY);Walk(12.44,CommonsY);
        Sign(TEXT("GINKGO COMMONS"));
        LocalReturn(true);
        Walk(12.44,CrossingY);Sign(TEXT("CROSSLINE  A    /    TO  B"));
        Walk(22.36,CrossingY);Passage(true);
        Ramp(-22.,TEXT("Ramp-up"));Ramp(-5.);Ramp(0.,TEXT("Platform-A"));
        Wing(1);
        Rail(2);
        Wing(2);
        Go(101.,59.5);Go(94.,59.5);Go(94.,69.5);
        Sign(TEXT("KILN MARKET\nFREIGHT"));Go(94.,82.);
        Go(94.,59.5);Go(101.,59.5);Rail(1);
        Ramp(0.);Ramp(-4.5,TEXT("Ramp-down"));Ramp(Link::Bend().Y);
        Passage(false);Walk(12.44,CrossingY);Walk(12.44,CommonsY);
        LocalReturn(false);
        Walk(12.44,CrossingY);Walk(22.36,CrossingY);Walk(22.36,-25.2);
        Street(14.12,-25.2);Street(11.97,-25.2);Street(11.97,-21.);
        Street(Eye().X,Eye().Y);Append(EWalk::ExchangeEnd);
    }
    void TrackTransfer() {
        const int Region=Pawn.StationRegion();
        const FVector Eye=PC.PlayerCameraManager->GetCameraLocation();
        const FVector Wheel=S.WheelFrame().InverseTransformPosition(Eye);
        const FVector Car=S.City->LocalFrame().InverseTransformPosition(Eye);
        const auto& Line=S.City->WestLine;
        if(PreviousRegion!=INDEX_NONE) {
            auto CheckDoor=[&](FVector Delta,double Height,bool Open) {
                const double Lateral=FMath::Sqrt(FMath::Max(0.,Delta.SizeSquared()-Height*Height));
                Test.AddInfo(FString::Printf(TEXT("Threshold leg %d, region %d to %d, height error %.5f cm, step %.2f cm, %.2f ms"),
                    Leg,PreviousRegion,Region,Height,Lateral,Dt*1000.));
                Test.TestTrue(TEXT("Door crossing is level, in stride, at the open stop"),
                    Open && FMath::Abs(Height)<3. && Lateral<=Dt*562.+.25);
                DoorRise=FMath::Max(DoorRise,FMath::Abs(Height));
                DoorTravel=FMath::Max(DoorTravel,Lateral);
            };
            if(Region!=PreviousRegion) {
                ++Crossings;
                const int Stop=Region==MeridianCity::PassengerRegion?PreviousRegion:Region;
                CheckDoor(Wheel-LastWheel,(Wheel-LastWheel).Dot(MeridianCity::RailFrame(Stop-1).GetUnitAxis(EAxis::Z)),
                    S.City->OpenAt(Stop) && (Region==MeridianCity::PassengerRegion || PreviousRegion==MeridianCity::PassengerRegion));
            }
            if(Region==1 && PreviousRegion==1 && Line.Open(Line.At) &&
               (FGinkgoLine::Coach(Car*.01)==INDEX_NONE)!=(FGinkgoLine::Coach(LastLocal*.01)==INDEX_NONE)) {
                ++WestCrossings;
                auto DeckZ=[](double X) {
                    using namespace GinkgoStreet;
                    return 100.*SillHeight*FMath::Clamp((X*.01-SillStart)/(SillEnd-SillStart),0.,1.);
                };
                FVector Delta=Car-LastLocal;
                Delta.Z-=DeckZ(Car.X)-DeckZ(LastLocal.X);
                CheckDoor(Delta,Delta.Z,FGinkgoLine::Door(Car.Y*.01,0.));
            }
            if(Region==1 && GinkgoExchange::OnRamp(MeridianCity::RailFrame(0.).InverseTransformPosition(Wheel)*.01)) {
                const auto Point=MeridianCity::RailFrame(0.).InverseTransformPosition(Wheel)*.01;
                StationGap=FMath::Max(StationGap,FMath::Abs(Point.Z-GinkgoExchange::Floor(Point.Y)-1.75)*100.);
            }
        }
        PreviousRegion=Region;LastWheel=Wheel;LastLocal=Car;
    }
    void PlanWest() {
        using namespace GinkgoStreet;
        Zone=1;
        auto GoTo=[&](double X,double Y,int Stop=-1,double Height=1.75) {
            Append(EWalk::LocalWalk,FString::FromInt(Stop),FVector(X,Y,Height));
        };
        auto Platform=[&](int Stop,double X,double Y){GoTo(X,Y,Stop);};
        auto Choose=[&](int Stop){Append(EWalk::LocalRide,FString::FromInt(Stop));};
        auto Arrive=[&](int Stop){Append(EWalk::LocalWait,FString::FromInt(Stop));};
        auto Board=[&](int Stop,double Y){
            Platform(Stop,14.565,Y);GoTo(LocalRailX,Y);
        };
        if(FParse::Param(FCommandLine::Get(),TEXT("WestCall")))Append(EWalk::LocalCall,TEXT("0"));
        Board(0,CommonsY);
        Visit(TEXT("LOCAL/01/R08"));
        Choose(1);Append(EWalk::LocalWait,TEXT("-1"));
        if(FParse::Param(FCommandLine::Get(),TEXT("WestSave"))){
            Append(EWalk::LocalSave,TEXT("1"));
            Append(EWalk::Stand);
            Choose(0);Append(EWalk::LocalWait,TEXT("-1"));
            Append(EWalk::LocalSave,TEXT("0"));GoTo(LocalRailX,CommonsY);Platform(0,13.,CommonsY);return;
        }
        Append(EWalk::Stand);
        GoTo(LocalRailX,FirstCarY+DoorOffset);
        Arrive(1);
        const int Last=FParse::Param(FCommandLine::Get(),TEXT("WestShort"))?1:Stops-1;
        for(int Stop=1;Stop<=Last;++Stop) {
            const double ExitY=Stop==1?FirstCarY+DoorOffset:CommonsY;
            Platform(Stop,13.29,ExitY);
            Platform(Stop,13.29,-25.2);
            GoTo(3.219,-25.2,Stop,5.95);
            GoTo(3.219,-21.25,Stop,5.95);
            if(FParse::Param(FCommandLine::Get(),TEXT("TideportWalk"))) {
                // From the stair, walk to each actual landmark and return to the boarding path.
                const double X=Stop==1?10.82:Stop==2?7.91:4.056;
                GoTo(X,-21.25,Stop,5.95);
                GoTo(X,-17.54,Stop,5.95);
                GoTo(X,-9.78,Stop,5.95);
                GoTo(X,-17.54,Stop,5.95);
                GoTo(X,-21.25,Stop,5.95);
                if(Stop==1) {
                    GoTo(14.08,-21.25,Stop,5.95);
                    GoTo(14.08,-27.19,Stop,5.95);
                    GoTo(17.41,-27.19,Stop,5.95);
                    GoTo(17.41,-17.17,Stop,10.09);
                    GoTo(17.41,-27.19,Stop,5.95);
                    GoTo(14.08,-27.19,Stop,5.95);
                    GoTo(14.08,-21.25,Stop,5.95);
                }
            }
            GoTo(14.941,-21.25,Stop,5.79);
            GoTo(3.219,-21.25,Stop,5.95);
            GoTo(3.219,-25.2,Stop,5.95);
            Platform(Stop,13.29,-25.2);
            const double DoorY=Stop==Last?SecondCarY-DoorOffset:CommonsY;
            Platform(Stop,13.29,DoorY);Board(Stop,DoorY);
            if(Stop==Last)Visit(TEXT("LOCAL/02/L09"));
            Choose(Stop==Last?0:Stop+1);
            Arrive(Stop==Last?0:Stop+1);
        }
        Append(EWalk::Stand);GoTo(LocalRailX,SecondCarY+DoorOffset);
        Platform(0,13.28,SecondCarY+DoorOffset);Platform(0,CommonsX,CommonsY);
    }
    bool West(const FStop& Step) {
        auto& Line=S.City->WestLine;
        const int Stop=FCString::Atoi(*Step.Label);
        const auto Pose=S.City->LocalFrame();
        const auto Eye=Pose.InverseTransformPosition(Pawn.GetActorLocation());
        const auto Cam=Pose.InverseTransformPosition(PC.PlayerCameraManager->GetCameraLocation());
        const auto Aim=Pose.GetRotation().Inverse()*PC.PlayerCameraManager->GetCameraRotation().Quaternion();
        const bool Aboard=FGinkgoLine::Coach(Eye*.01)!=INDEX_NONE;
        if(Step.Op==EWalk::LocalWalk) {
            const FTransform Basis=Stop<0?Pose:
                FTransform(FVector(0.,0.,-100.*GinkgoStreet::ServiceDrop))*GinkgoStreet::Frame(Stop)*S.WheelFrame();
            if(!Steer(Basis.TransformPosition(Step.At*100.),true))return false;
            const double H=Basis.InverseTransformPosition(Pawn.GetActorLocation()).Z;
            Test.TestTrue(FString::Printf(TEXT("L%d correct support height %.2f cm"),Stop+1,H),
                FMath::Abs(H-(Stop<0?193.6:Step.At.Z*100.))<24. && Pawn.StationRegion()==1);
            if(Stop>=0 && Step.At.Z>5. && Step.At.X>14.)Still=FString::Printf(TEXT("Exit%02d"),Stop+1);
            if(Exchange && Step.At.X>45.)Still=FString::Printf(TEXT("Gallery-%02d"),Leg);
            return true;
        }
        if(Step.Op==EWalk::LocalCall) {
            if(!Phase){F=true;Phase++;return false;}
            return Line.Open(Stop);
        }
        if(Step.Op==EWalk::LocalRide) {
            const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
            if(!Phase){RouteKey=Keys[Stop];Key(RouteKey,true);Phase++;return false;}
            Key(RouteKey,false);
            // Hold a non-axial view. Looking straight across the car is
            // insensitive to accumulated projection onto the wrong tangent.
            if(!R.SavedState().Seat.IsNone() && Age<1.1) {
                const double U=FMath::Clamp((Age-.08)/.96,0.,1.);
                const double Degrees=34.*FMath::SmoothStep(0.,1.,U);
                const double Yaw=FMath::DegreesToRadians(Degrees);
                const double Side=Stop==0?1.:-1.;
                Steer(Pose.TransformVectorNoScale(FVector(Side*FMath::Cos(Yaw),Side*FMath::Sin(Yaw),-.042)),false,true);
            }
            return Line.To==Stop && Line.Phase==FGinkgoLine::EPhase::Running;
        }
        if(Step.Op==EWalk::LocalSave) {
            if(!Phase) {
                WatchEye=Eye;WatchAim=Aim;
                Test.TestTrue(TEXT("Saving aboard moving train"),Aboard && Line.Speed>1. && Pawn.WriteCheckpoint());Phase++;
            }else if(Phase==1 && Age>1.) {
                Test.TestTrue(TEXT("Loaded local checkpoint"),Pawn.ContinueCheckpoint());Phase++;
            }else if(Phase==2 && Age>1.45) {
                Test.TestTrue(TEXT("Destination restored open with original eye, seat and view"),Line.Open(Stop) &&
                    FVector::Distance(Eye,WatchEye)<.16 && WatchAim.AngularDistance(Aim)<.0001 &&
                    (Stop?R.SavedState().Seat==TEXT("LOCAL/01/R08"):R.SavedState().Seat.IsNone()));
                return true;
            }
            return false;
        }
        if(!Aboard || Pawn.StationRegion()!=1) {
            Test.AddError(TEXT("Detached from local train ")+Eye.ToString());Leg=Route.Num();return false;
        }
        if(Age<.45 || !Phase) {
            Phase=1;WatchEye=Cam;WatchAim=Aim;Drift=Turn=0;Samples=0;
        }else{
            Drift=FMath::Max(Drift,FVector::Dist(Cam,WatchEye));
            Turn=FMath::Max(Turn,FMath::RadiansToDegrees(Aim.AngularDistance(WatchAim)));++Samples;
            if(Phase==1 && Age>3.5){
                Still=FString::Printf(TEXT("Ride%02d-%02d"),Leg,Line.To+1);Phase++;
            } else if(Phase==2 && Line.Speed>29. && Age>11.) {
                Still=FString::Printf(TEXT("Cruise%02d"),Leg);Phase++;
            }
        }
        if(Stop<0?Age<7.:!Line.Open(Stop))return false;
        Test.AddInfo(FString::Printf(TEXT("Local ride %d, %s, %d camera samples, max drift %.6f cm, angle %.7f deg"),
            Leg,R.SavedState().Seat.IsNone()?TEXT("standing"):TEXT("seated"),Samples,Drift,Turn));
        Test.TestTrue(TEXT("Camera locked to carriage during motion"),Samples>40 && Drift<.15 && Turn<.002);
        if(!R.SavedState().Seat.IsNone())
            Test.TestTrue(TEXT("Passenger holds an angled view along the seat row"),FMath::Abs(WatchAim.GetAxisX().Y)>.33);
        if(Stop>=0) {
            Test.TestTrue(TEXT("Car stopped level with platform"),Line.Speed==0. && Line.Position==Stop);
            Still=FString::Printf(TEXT("Arrival%02d"),Stop+1);
        }
        return true;
    }
    void PlanStreet() {
        Zone=1;
        using namespace GinkgoStreet;
        auto Walk=[&](double X,double Y,int Level=0) {
            Append(EWalk::StreetStep,{},FVector(X,Y,1.75+(Level<0?-GinkgoStreet::ServiceDrop:Level*GinkgoStreet::Rise)));
        };
        // Use the existing A lift apron, westbound cross street and window path.
        if(!FParse::Param(FCommandLine::Get(),TEXT("AtCanal"))) {
            if(FParse::Param(FCommandLine::Get(),TEXT("FromGarden"))) {
                Sign(TEXT("A    /    GLASS GARDEN"));
                Go(GardenX,59.5);Go(101.36,59.5);Go(101.36,33.);Go(92.,33.);
            }
            Go(92,0);Go(92,-4.6);Go(75.,-4.6);
            // Take the open aisle between the court's two round planters.
            Go(66.,.95);Go(44.,.95);Go(0.,0);Go(-74.,0);
            Go(-92.,0);Go(-92.,11.3);Go(-100.6,16.9);Walk(4.03,-21.);
        }
        Walk(9.01,-21.);Walk(11.97,-21.);Walk(11.97,-25.20);Walk(14.31,-25.20);
        Walk(22.36,-25.20,-1);Walk(22.36,CrossingY,-1);
        Walk(12.24,CrossingY,-1);Walk(12.24,CommonsY,-1);
        Sign(TEXT("GINKGO COMMONS"));
        Visit(TEXT("LOCAL/BENCH01"));Append(EWalk::Stand);
        Walk(12.24,CommonsY,-1);
        for(double CarY:{FirstCarY,SecondCarY}) {
            Walk(14.61,CarY-DoorOffset,-1);
            Walk(LocalRailX,CarY-DoorOffset,-1);
            Visit(CarY==FirstCarY?TEXT("LOCAL/01/R08"):TEXT("LOCAL/02/L09"));Append(EWalk::Stand);
            Walk(LocalRailX,CarY+DoorOffset,-1);
            Walk(14.61,CarY+DoorOffset,-1);
        }
        Walk(12.24,CommonsY+4.62,-1);
        Visit(TEXT("LOCAL/BENCH02"));Append(EWalk::Stand);
        Walk(CommonsX,CommonsY,-1);Sign(TEXT("EXIT 01   /   STREET + CROSSLINE"));
        Walk(12.24,CrossingY,-1);Walk(22.36,CrossingY,-1);
        Walk(22.36,-25.20,-1);Walk(14.08,-25.20);Walk(11.98,-25.20);
        Walk(11.98,-21.);Walk(4.02,-21.);Walk(4.02,0.);
        Walk(13.62,0.);Walk(21.36,0.,1.);Walk(21.36,8.64,1.);
        Visit(TEXT("GINKGO/204/ENTRY"));Walk(17.,8.70,1.);
        Visit(TEXT("GINKGO/204/VIEW"));Append(EWalk::Stand);
        Visit(TEXT("GINKGO/204/LIGHT"));Visit(TEXT("GINKGO/204/BED"));Append(EWalk::Stand);
        Walk(16.65,9.,1.);Visit(TEXT("GINKGO/204/TAP"));
        Walk(16.91,8.7,1.);Walk(21.36,8.7,1.);Visit(TEXT("GINKGO/204/ENTRY"));
        Walk(21.36,2.62,1.);Walk(13.32,2.62,2.);Walk(13.32,0.,2.);
        Walk(21.35,0.,2.);Walk(21.35,-8.1,2.);Visit(TEXT("GINKGO/303/ENTRY"));
        Walk(16.90,-8.1,2.);Walk(21.35,-8.1,2.);Visit(TEXT("GINKGO/303/ENTRY"));
        Walk(21.35,0.,2.);Walk(13.32,0.,2.);Walk(13.32,2.62,2.);
        Walk(21.48,2.62,1.);Walk(21.48,0.,1.);Walk(9.64,0.);Walk(4.19,0.);
        Walk(4.19,21.);Walk(9.6,21.);Walk(4.19,21.);Walk(4.19,28.);
        Append(EWalk::StreetCheck);
    }
    void PlanWorks() {
        // Start at the Crossline threshold. Use the actual doors of the transfer
        // hall, cross the main gallery, visit B22-N3 and B23-S3 and return.
        Zone=2;
        Go(94,59.5);Go(80,59.5);Go(58.24,59.5);Go(58.24,55.1);
        Visit(TEXT("B/TRANSFER/1"));Go(57.62,48.37);
        Append(EWalk::WaitJob,TEXT("B/TRANSFER/1"));Visit(TEXT("B/TRANSFER/1/OUT"));
        Go(58.24,55.1);Go(58.24,59.5);Go(41.51,59.5);Go(41.51,38.53);
        Go(21.6,38.53);Go(21.6,24.91);Go(17.4,24.91);
        Visit(TEXT("B22-N3/Assay2"));Append(EWalk::WaitJob,TEXT("B22-N3/Assay2"));Visit(TEXT("B22-N3/Assay2"),false);
        Go(17.4,24.91);Go(21.6,24.91);Go(21.6,71.9);Go(25.8,71.9);
        Visit(TEXT("B23-S3/Workshop2"));Append(EWalk::WaitJob,TEXT("B23-S3/Workshop2"));Visit(TEXT("B23-S3/Workshop2"),false);
        Go(25.8,71.9);Go(21.6,71.9);Go(21.6,65.32);
        Go(41.49,65.32);Go(41.49,59.5);Go(80.,59.5);Go(98.,59.5);Append(EWalk::Inventory);
    }
    void PlanCity(bool Apron) {
        if(Apron){Go(410,150);Go(410,58);}
        Go(410,49);Go(410,44.2);Go(422,44.2);Go(432.05,40.10);Sign(TEXT("MERIDIAN STATION    /    PUBLIC ROUTES"));
        // Walk back to the aisle on this side of the directory before crossing
        // its line. The display case has a solid, three-metre-wide half-span.
        Go(432.05,44.2);Go(438,44.2);Go(439.20,50.2);Append(EWalk::Atlas);Go(438,44.2);
        Sign(TEXT("CENTRAL STATION\nA"));Look(TEXT("central"),{445,50.2,93.1});
        Go(422,44.2);Go(410,44.2);Go(410,51.5);Ride(1);
        Go(92,0);Go(92,-4.6);
        if(FreightTrip)Append(EWalk::Hop,TEXT("Lantern-jump"));
        Go(84.65,-4.6);Sign(TEXT("LANTERN COURT\n22 EAST"));Go(75.,-4.6);
        Sign(TEXT("LANTERN COURT\nLIFT 01"));
        Go(92,-4.6);Go(92,9.6);Visit(TEXT("A22E/CURTAIN01"));
        // Exit through the room's front opening before following the
        // longitudinal promenade. The privacy return closes the diagonal.
        Go(92,9.6);Go(92,33);Go(98,33);Visit(TEXT("A22E/GARDEN01"));Append(EWalk::LookOut);Append(EWalk::Stand);
        Go(101,59.5);
        if(FreightTrip) {Append(EWalk::Hop,TEXT("Garden-jump")); PlanExchange(true);}
        Rail(2);
        Go(98,59.5);Go(94,59.5);Go(94,69.5);Sign(TEXT("KILN MARKET\nFREIGHT"));
        Go(94,92.);Visit(TEXT("B22E/BASALT01"));Go(94,92.);Go(94,120);Go(94,138);
        Go(101.45,136.5);Go(101.45,142.8);
        Visit(TEXT("B22E/TERRACE01"));Look(TEXT("terrace-ship"),{203,2,10});Append(EWalk::Stand);
        Go(102.15,143.);Go(102.15,153.);Yard(110.,0);Yard(113.,0);Yard(113.,-12.);
        Look(TEXT("whole-ship"),{203,2,11});Yard(113.,0);Yard(177.,0);Yard(177.,10.);
        Look(TEXT("section-join"),{196,11,9});Yard(177.,0);Yard(112.,0);Go(100.5,153.);
        Go(94,144);Go(94,81.5);Sign(TEXT("KILN MARKET\nCROSSLINE B"));Go(94,59.5);Go(101,59.5);Rail(1);
        Go(101,59.5);Go(92,59.5);Go(92,0);Ride(0);
        Go(410,51.4);Go(410,57);Go(410,177);Go(417.5,185);Go(405,276);Go(404,295);
        Append(EWalk::Finish);
    }
    FVector CityPoint(FVector P) const {
        return (MeridianHabitat::DeckFrame(P.X,(Zone==1?0.:180.)+FMath::RadiansToDegrees(P.Y/MeridianHabitat::FloorRadius))*S.WheelFrame()).TransformPosition({0,0,P.Z*100.});
    }
    bool Crossline(int To) {
        auto& Line=*S.City;
        const FTransform Platform=MeridianCity::RailFrame(Zone-1)*S.WheelFrame(),Car=Line.TrainFrame();
        auto PlatformPoint=[&](double X,double Y,double Z=1.75){return Platform.TransformPosition(FVector(X,Y,Z)*100.);};
        switch(Phase) {
        case 0:if(((Exchange || FreightTrip) && Zone==1) || Steer(PlatformPoint(-12.9,0),true))++Phase;break;
        case 1:if(Steer(PlatformPoint(-6.6,0),true))++Phase;break;
        case 2:if(Steer(PlatformPoint(-6.6,1.79,1.36),false)){F=true;++Phase;}break;
        case 3:if(Line.OpenAt(Zone)) {
            if(Exchange)Still=FString::Printf(TEXT("Call-%d"),Zone);++Phase;
        }break;
        case 4:if(Steer(PlatformPoint(-3.6,0),true))++Phase;break;
        case 5:if(Steer(Car.TransformPosition({0,0,175}),true)){
            Test.TestEqual(TEXT("Walked across the open threshold into the coach"),Pawn.StationRegion(),MeridianCity::PassengerRegion);++Phase;}break;
        case 6:if(Steer(Car.TransformPosition({187,0,143}),false)){F=true;++Phase;}break;
        case 7:if(Steer(Car.TransformPosition({0,-270,175}),true))++Phase;break;
        case 8:{
            if(!Exchange)Steer(Car.TransformVectorNoScale({-1.,-.28,.08}),false,true);
            else {
                if(Pawn.StationRegion()!=MeridianCity::PassengerRegion) {
                    Test.AddError(TEXT("Premature exit from Crossline"));Leg=Route.Num();return false;
                }
                if(!WatchCrossline) {
                    if(Steer(Car.TransformVectorNoScale({-1.,-.67,.08}),false,true)) {
                        WatchCrossline=true;MarkTime=Time;Samples=0;Drift=Turn=0.;
                    }
                }else{
                    const auto Eye=Car.InverseTransformPosition(PC.PlayerCameraManager->GetCameraLocation());
                    const auto Aim=Car.GetRotation().Inverse()*PC.PlayerCameraManager->GetCameraRotation().Quaternion();
                    if(Time-MarkTime<.45 || !Samples) {WatchEye=Eye;WatchAim=Aim;Samples=1;}
                    else{
                        Drift=FMath::Max(Drift,FVector::Dist(Eye,WatchEye));
                        Turn=FMath::Max(Turn,FMath::RadiansToDegrees(Aim.AngularDistance(WatchAim)));++Samples;
                        if(Line.Phase==MeridianCity::ERailPhase::Running && Line.Opening!=0.)
                            Test.AddError(TEXT("Train in motion with open doors"));
                        if(Samples==60)Still=FString::Printf(TEXT("Crossline-%d"),To);
                        if(Samples==320)Still=FString::Printf(TEXT("Cruise-to-%d"),To);
                    }
                }
            }
            if(Line.OpenAt(To)){
                if(Exchange) {
                    Test.AddInfo(FString::Printf(TEXT("Crossline %d to %d, %d camera samples, max drift %.6f cm, angle %.7f deg"),
                        Zone,To,Samples,Drift,Turn));
                    Test.TestTrue(TEXT("Crossline holds carriage-relative eye and oblique view through arrival"),
                        WatchCrossline && Samples>100 && Drift<.15 && Turn<.002 && FMath::Abs(WatchAim.GetAxisX().Y)>.36);
                    WatchCrossline=false;Still=FString::Printf(TEXT("Crossline-arrival-%d"),To);
                }
                Zone=To;++Phase;
            }
            break;}
        case 9:if(Steer(Car.TransformPosition({0,0,175}),true))++Phase;break;
        case 10:if(Steer(PlatformPoint(-3.75,0),true)) {Test.TestEqual(TEXT("Exited at the named platform"),Pawn.StationRegion(),To);return true;}break;
        }
        return false;
    }
    void BuildRoute() {
        Sign(TEXT("RECEIVING   /   01"));Go(410,51.4);Visit(TEXT("D01/PARCEL01"));Go(410,52);Ride(1);
        Sign(TEXT("A22 EAST"));Aisle();Go(92,-24.6);Sign(TEXT("PERSONAL LOCKERS"));Visit(TEXT("A22E/LOCKER01"));
        Aisle();Go(92,-12.65);Sign(TEXT("SHOWER   /"));Visit(TEXT("A22E/STALL01"));Visit(TEXT("A22E/SHOWER01"));
        Visit(TEXT("A22E/STALL01"),false);Visit(TEXT("A22E/STALL01"),false);
        Visit(TEXT("A22E/SHOWER01"),false);Go(89,-12);
        Aisle();Go(92,-8.9);Visit(TEXT("A22E/BASIN01"));Aisle();Go(92,9.6);
        Visit(TEXT("A22E/CURTAIN01"));Visit(TEXT("A22E/LAMP01"));Visit(TEXT("A22E/BED01"));
        Append(EWalk::Stand);Aisle();Go(92,-1.6);Go(101,-1.6);
        Visit(TEXT("A22E/WINDOW01"));Append(EWalk::LookOut);Append(EWalk::Stand);
        Go(101,-2.);Go(92,0.);Ride(2);
        Sign(TEXT("B22 EAST"));Aisle();Go(92,-43);Sign(TEXT("SERVICE   /   W-17"));Visit(TEXT("B22E/STORES01"));
        Visit(TEXT("B22E/COLD01"));Visit(TEXT("B22E/GALLEYBASIN01"));Visit(TEXT("B22E/TRAYS01"));
        Visit(TEXT("B22E/SERVE01"));Visit(TEXT("B22E/GALLEYWATER01"));
        Aisle();Go(92,10);Sign(TEXT("06   TABLES"));Visit(TEXT("B22E/TABLE01"));Append(EWalk::Eat);Append(EWalk::Stand);
        Aisle();Go(92,19.3);Sign(TEXT("07   RETURN TRAYS"));Visit(TEXT("B22E/RETURN01"));Visit(TEXT("B22E/DISHWASH01"));
        Aisle();Go(92,-1.6);Go(101,-1.6);Visit(TEXT("B22E/WINDOW01"));Append(EWalk::LookOut);Append(EWalk::Stand);
        Go(101,-2.);Go(92,0);Ride(0);Go(410,51.4);Go(410,57);Go(410,177);Append(EWalk::Finish);
    }
    void Record(int32 Width,int32 Height,const TArray<FColor>& Data) {
        const FImageView Image(Data.GetData(),Width,Height);
        if(Film) {
            FrameTimes+=FString::Printf(TEXT("%d,%.7f\n"),Frame,Audio.Elapsed());
            FImageUtils::SaveImageByExtension(*(Dir/TEXT("frames")/FString::Printf(TEXT("%06d.jpg"),Frame++)),Image,90);
        }
        if(!Still.IsEmpty()) {FImageUtils::SaveImageByExtension(*(Dir/(Still+TEXT(".jpg"))),Image,94);Still.Reset();}
    }
    void Advance() {
        const auto& C=Route[Leg];
        UE_LOG(LogTemp,Display,TEXT("Residence walk leg %d op %d %s OK in %.2f s, zone %d"),Leg,int(C.Op),*C.Label,Age,Zone);
        const FString Action=C.Label.Replace(TEXT("\n"),TEXT(" / "));
        if(CityRoute)Marks+=FString::Printf(TEXT("%d,%.3f,%d,%d %s,%.7f\n"),Frame,Time,Zone,int(C.Op),*Action,FPlatformTime::Seconds());
        else Marks+=FString::Printf(TEXT("%d,%.3f,%d,%d %s\n"),Frame,Time,Zone,int(C.Op),*Action);
        ++Leg;Phase=0;Age=0.;MarkTime=Time;
    }
    bool Lift(int To) {
        switch(Phase) {
        case 0:if(Steer(Lobby(Zone,3.40,1.18),true))++Phase;break;
        case 1:if(S.OpenAt(Zone))Phase=3;
            else if(Steer(Lobby(Zone,2.385,1.61)-S.LandingFrame(Zone).GetUnitAxis(EAxis::Z)*33.,false)){F=true;++Phase;}break;
        case 2:if(S.OpenAt(Zone))++Phase;break;
        case 3:if(Steer(Lobby(Zone,3.16,0),true))++Phase;break;
        case 4:if(Steer(S.CarFrame().TransformPosition({-65,0,175}),true))++Phase;break;
        case 5:if(Steer(S.CarFrame().TransformPosition({-162,0,152}),false)){F=true;++Phase;MarkTime=Time;}break;
        case 6:if(Time-MarkTime>.45) {
            if(auto B=SurveyTestUI::FindButton(GEngine->GameViewport->GetWindow().ToSharedRef(),
                 FString::Printf(TEXT("%d    %s"),To+1,MeridianHabitat::Name(To)))){B->SimulateClick();++Phase;}
        }break;
        case 7:Steer(S.CarFrame().TransformPosition({180,0,163}),false);
            if(S.OpenAt(To)){Zone=To;++Phase;}break;
        case 8:if(Steer(Lobby(Zone,3.85,0),true)) {
            Test.TestEqual(TEXT("Physical lift exit reaches selected floor"),Pawn.StationRegion(),Zone?Zone:INDEX_NONE);return true;
        }break;
        }
        return false;
    }
    bool Reading(const FString& Prefix) {
        TInlineComponentArray<UTextRenderComponent*> Signs(&S);
        Signs.Sort([&](const auto& A,const auto& B){return FVector::DistSquared(A.GetComponentLocation(),Pawn.GetActorLocation())<
                FVector::DistSquared(B.GetComponentLocation(),Pawn.GetActorLocation());});
        for(auto* T:Signs)if(T->IsVisible() && T->Text.ToString().StartsWith(Prefix) &&
            FVector::DistSquared(T->GetComponentLocation(),Pawn.GetActorLocation())<FMath::Square(1600.)) {
            const FVector At=T->GetComponentLocation();
            if(CityRoute && T->GetForwardVector().Dot((Pawn.GetActorLocation()-At).GetSafeNormal())<.22)continue;
            if(!Steer(At,false))return false;
            FVector2D Pixel;
            if(!PC.ProjectWorldLocationToScreen(At,Pixel))continue;
            FHitResult Hit;
            if(S.GetWorld()->LineTraceSingleByChannel(Hit,Pawn.GetActorLocation(),At,ECC_Visibility) &&
                FVector::DistSquared(Hit.ImpactPoint,At)>FMath::Square(26.))continue;
            if(CityRoute) {
                if(Phase==0){MarkTime=Time;++Phase;}
                if(Time-MarkTime<.85)return false;
            }
            Test.AddInfo(TEXT("Visible world sign: ")+T->Text.ToString().Replace(TEXT("\n"),TEXT(" / ")));
            Still=FString::Printf(TEXT("%02d-directory"),Leg);return true;
        }
        return false;
    }
    bool Fitting(const FStop& Step) {
        const FDevice* D=R.Layout().Find(*Step.Label);
        if(!D){Test.AddError(TEXT("Missing addressed fitting ")+Step.Label);return true;}
        const auto FrameOf=FrameOfZone();
        if(Phase==0) {
            if(!Step.Approach || Steer(FrameOf.TransformPosition(D->Approach),true))++Phase;
        } else if(Phase==1) {
            if(!Steer(FrameOf.TransformPosition(D->Touch),false))return false;
            const FVector Eye=FrameOf.InverseTransformPosition(Pawn.GetActorLocation());
            const auto* Found=R.Focus(Zone,Eye,FrameOf.InverseTransformVectorNoScale(PC.PlayerCameraManager->GetCameraRotation().Vector()));
            if(!Found || Found->Id!=D->Id)return false;
            F=true;MarkTime=Time;++Phase;
        } else if(Time-MarkTime>.82) {
            const auto& State=R.SavedState();bool Correct=true;
            if(D->Action==EAction::Parcel)Correct=State.FilterLocation==TEXT("IN TRANSIT");
            if(D->Action==EAction::Stock)Correct=State.FilterLocation==D->Id;
            if(D->Action==EAction::Curtain || D->Action==EAction::Reading || D->Action==EAction::Locker)Correct=R.Setting(D->Id);
            if(D->Action==EAction::Reading)Correct&=!R.Setting(TEXT("A22E/LAMP02"));
            if(D->Action==EAction::Hands)Correct=State.HandsClean;
            if(D->Action==EAction::Door && !R.Setting(D->Id))Correct&=R.CabinFilterHz()<3500.f;
            if(D->Action==EAction::Shower && Step.Approach)Correct=State.Shower==D->Id;
            if(D->Action==EAction::Tray)Correct=State.Tray==EStationTray::Clean && State.TraySource==D->Id;
            if(D->Action==EAction::Serve)Correct=State.Tray==EStationTray::Served;
            if(D->Action==EAction::Return)Correct=State.Tray==EStationTray::None && State.TraySource.IsNone();
            if(D->Action==EAction::Sit || D->Action==EAction::Dine || D->Action==EAction::Rest)Correct=State.Seat==D->Id;
            Test.TestTrue(TEXT("Physical F interaction: ")+Step.Label,Correct);
            if(D->Action==EAction::Rest || D->Action==EAction::Shower || D->Action==EAction::Serve || D->Action==EAction::Dine || D->Action==EAction::Sit)
                Still=FString::Printf(TEXT("%02d-%s"),Leg,*Step.Label.Replace(TEXT("/"),TEXT("-")));
            if(D->Action==EAction::Dine && FParse::Param(FCommandLine::Get(),TEXT("ResidenceSave"))) {
                DidSave=Pawn.WriteCheckpoint();
                Test.TestTrue(TEXT("Separate profile saves seated hot meal"),DidSave);
                FFileHelper::SaveStringToFile(FString::Printf(TEXT("%.5f"),State.ClockSeconds),*(Dir/TEXT("saved-meal.txt")));
            }
            return true;
        }
        return false;
    }
public:
    FStationLifeWalk(FAutomationTestBase& T,ASurveyPawn& P,ASurveyOrbitalStation& Station,bool IsCity=false,bool Apron=false,bool Works=false,bool Street=false,bool WestLine=false,bool Transfer=false,EUpperVisit VisitMode=EUpperVisit::None)
        :Test(T),Pawn(P),S(Station),R(*Station.Residence),PC(*CastChecked<APlayerController>(P.GetController())),
         Film(FParse::Param(FCommandLine::Get(),TEXT("StationLifeFilm"))),HUD(PC.GetHUD()->bShowHUD),Fixed(S.GetActorTransform()) {
        FParse::Value(FCommandLine::Get(),TEXT("HabitatOutput="),Dir);
        CityRoute=IsCity;Exchange=Transfer;
        FreightTrip=FParse::Param(FCommandLine::Get(),TEXT("FreightVoyage"));
        if(IsCity){if(VisitMode!=EUpperVisit::None)PlanGarden(VisitMode==EUpperVisit::Tea);else if(Exchange)PlanExchange();else if(WestLine)PlanWest();else if(Street)PlanStreet();else if(Works)PlanWorks();else PlanCity(Apron);Marks=TEXT("frame,seconds,zone,action,wall_clock\n");}else BuildRoute();
        IFileManager::Get().MakeDirectory(*(Dir/TEXT("frames")),true);
        Hook=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FStationLifeWalk::Record);
        if(Film)Test.TestTrue(TEXT("Game master mix ready for the film"),Audio.Start(&Pawn,Exchange?640.f:260.f));
    }
    ~FStationLifeWalk() {
        UGameViewportClient::OnScreenshotCaptured().Remove(Hook);
        if(RouteKey.IsValid())Key(RouteKey,false);
        Key(EKeys::W,false);Key(EKeys::F,false);Key(EKeys::E,false);Key(EKeys::F8,false);
        PC.GetHUD()->bShowHUD=HUD;
        FFileHelper::SaveStringToFile(Marks,*(Dir/TEXT("walk.csv")));
        if(Film)FFileHelper::SaveStringToFile(FrameTimes,*(Dir/TEXT("frame-times.csv")));
    }
    bool Update() override {
        Dt=Pawn.GetWorld()->GetDeltaSeconds();Age+=Dt;Time+=Dt;Walking=F=E=false;
        if(FreightTrip && Test.HasAnyErrors())return true;
        if(Initial){Initial=false;if(HUD && !FParse::Param(FCommandLine::Get(),TEXT("WestHUD")))Key(EKeys::F8,true);return false;}
        Key(EKeys::F8,false);
        if(Leg>=Route.Num()) {
            if(Film)Audio.Finish(Dir/TEXT("StationMix.wav"),Test);return true;
        }
        const auto Step=Route[Leg];
        if(Exchange)TrackTransfer();
        const double RailLimit=3.*(MeridianCity::RideSeconds+2.*MeridianCity::GateSeconds)+MeridianCity::DwellSeconds+35.;
        const bool FixedWalk=Step.Op==EWalk::Go && Zone==0;
        if(Age>(Step.Op==EWalk::LocalWait || Step.Op==EWalk::LocalCall?94.:Step.Op==EWalk::Train?RailLimit:Step.Op==EWalk::Lift?85.:FixedWalk?66.:32.)) {
            const auto LE=FrameOfZone().InverseTransformPosition(Pawn.GetActorLocation());
            const auto* D=R.Layout().Find(*Step.Label);
            const auto Dirn=FrameOfZone().InverseTransformVectorNoScale(PC.PlayerCameraManager->GetCameraRotation().Vector());
            const auto* Focus=R.Focus(Zone,LE,Dirn);
            Test.AddError(FString::Printf(TEXT("Leg %d op %d %s phase %d, region %d, eye %s, target distance %.2f cm, focus %s, notice %s"),
                Leg,int(Step.Op),*Step.Label,Phase,Pawn.StationRegion(),*(Zone?Deck().InverseTransformPosition(Pawn.GetActorLocation())*.01:LE*.01).ToString(),
                D?FVector::Dist(LE,D->Touch):FVector::Dist(LastAttempt,Pawn.GetActorLocation()),Focus?*Focus->Id.ToString():TEXT("-"),*Pawn.Notice));
            Still=TEXT("blocked");FScreenshotRequest::RequestScreenshot(false);Leg=Route.Num();return false;
        }
        bool Done=false;
        FKey Valve;
        if(FixedWalk && WaitForStationLock(S,Pawn.GetActorLocation(),Step.At.Y<Fixed.InverseTransformPosition(Pawn.GetActorLocation()).Y*.01,
            [&](FKey K){Valve=K;})) {
            Key(EKeys::W,false);Key(EKeys::F,Valve==EKeys::F);Key(EKeys::G,Valve==EKeys::G);return false;
        }
        Key(EKeys::G,false);
        switch(Step.Op) {
        case EWalk::Hop:{
            const FVector Eye=S.WheelFrame().InverseTransformPosition(Pawn.GetActorLocation());
            const double Radius=FVector2D(Eye.Y,Eye.Z).Size();
            if(!Phase) {
                JumpStart=Radius;PeakHeight=0.;Phase=1;Key(EKeys::SpaceBar,true);
            } else {
                Key(EKeys::SpaceBar,false);
                PeakHeight=FMath::Max(PeakHeight,JumpStart-Radius);
                if(Age>1.25) {
                    Test.TestTrue(TEXT("Jump and return to rotating floor"),PeakHeight>70. &&
                        FMath::Abs(Radius-JumpStart)<3. && Pawn.StationRegion()==1);
                    Still=Step.Label;Done=true;
                }
            }
            break;}
        case EWalk::Garden:Done=WalkGarden(Step);break;
        case EWalk::Wing:{
            const int Stop=FCString::Atoi(*Step.Label);
            const FTransform Platform=MeridianCity::RailFrame(Stop-1)*S.WheelFrame();
            Done=Steer(Platform.TransformPosition(Step.At*100.),true);
            if(Done) {
                const FVector Eye=Platform.InverseTransformPosition(Pawn.GetActorLocation());
                Test.TestTrue(TEXT("Crossline gallery retains platform gravity and support"),
                    Pawn.StationRegion()==Stop && FMath::Abs(Eye.Z-175.)<6.);
                if(Step.At.Y>20.)Still=Stop==1?TEXT("GlassGarden"):TEXT("KilnMarket");
            }
            break;}
        case EWalk::Ramp:{
            const auto A=MeridianCity::RailFrame(0.)*S.WheelFrame();
            Done=Steer(A.TransformPosition(Step.At*100.),true);
            if(Done) {
                const auto Eye=A.InverseTransformPosition(Pawn.GetActorLocation());
                Test.TestTrue(TEXT("Ramp remains on A deck"),Pawn.StationRegion()==1 && FMath::Abs(Eye.Z-Step.At.Z*100.)<6.);
                Still=Step.Label;
            }
            break;}
        case EWalk::ExchangeEnd:{
            const auto Origin=GinkgoStreet::Frame()*S.WheelFrame();
            const auto Offset=Origin.InverseTransformPosition(Pawn.GetActorLocation())-GinkgoStreet::Eye()*100.;
            Test.AddInfo(FString::Printf(TEXT("Exchange: west %d, crossline %d, peak doorway height error %.4f cm, stride %.3f cm, ramp error %.4f cm, returned %.2f cm from start"),
                WestCrossings,Crossings,DoorRise,DoorTravel,StationGap,Offset.Size()));
            Test.TestTrue(TEXT("Both lines twice, continuous walk out and home"),
                Pawn.StationRegion()==1 && R.SavedState().Seat.IsNone() && Offset.Size()<26. &&
                Crossings==4 && WestCrossings==8 && StationGap<4. && Fixed.Equals(S.GetActorTransform(),.001));
            Still=TEXT("Back-at-Ginkgo");Done=true;break;}
        case EWalk::LocalWalk:case EWalk::LocalRide:case EWalk::LocalWait:
        case EWalk::LocalCall:case EWalk::LocalSave:Done=West(Step);break;
        case EWalk::Atlas:
            if(Phase==0 && Steer(Fixed.TransformPosition(FVector(440.64,50.2,91.48)*100.),false)){
                ChartBefore=S.City->ChartSelection();F=true;++Phase;MarkTime=Time;
            }else if(Phase==1 && Time-MarkTime>.75) {
                Test.TestTrue(TEXT("F advances the public chart to another actual atlas body"),S.City->ChartSelection()!=ChartBefore);
                Still=TEXT("live-atlas");Done=true;
            }
            break;
        case EWalk::Sign:Done=Reading(Step.Label);break;
        case EWalk::StreetStep:{
            const auto Basis=GinkgoStreet::Frame()*S.WheelFrame();
            Done=Steer(Basis.TransformPosition(Step.At*100.),true);
            if(Done) {
                const double Height=Basis.InverseTransformPosition(Pawn.GetActorLocation()).Z*.01;
                Test.TestTrue(FString::Printf(TEXT("Walk leg %d correct deck %.3f / %.3f"),Leg,Height,Step.At.Z),
                              FMath::Abs(Height-Step.At.Z)<.31);
            }
            break;
        }
        case EWalk::StreetCheck:
            Test.TestTrue(TEXT("Both floors returned to street with doors closed, tap and light operated"),
                 Pawn.StationRegion()==1 && R.SavedState().Seat.IsNone() && R.SavedState().HandsClean &&
                 !R.Setting(TEXT("GINKGO/204/ENTRY")) && !R.Setting(TEXT("GINKGO/303/ENTRY")) && R.Setting(TEXT("GINKGO/204/LIGHT")));
            Done=true;break;
        case EWalk::Go:Done=Steer(Zone?(CityRoute?CityPoint(Step.At):DeckAt(Step.At)):Fixed.TransformPosition(FVector(Step.At.X,Step.At.Y,91.775)*100.),true);break;
        case EWalk::Train:Done=Crossline(FCString::Atoi(*Step.Label));break;
        case EWalk::YardWalk:Done=Steer((MeridianCity::YardFrame()*S.WheelFrame()).TransformPosition(Step.At*100.),true);break;
        case EWalk::Sight:{
            FTransform Site=Zone?MeridianCity::YardFrame()*S.WheelFrame():Fixed;
            if(Steer(Site.TransformPosition(Step.At*100.),false)) {
                if(Phase==0){MarkTime=Time;++Phase;}
                if(Time-MarkTime>1.8){Still=Step.Label;Done=true;}
            }break;}
        case EWalk::Aisle:{
            const FVector P=Deck().InverseTransformPosition(Pawn.GetActorLocation())*.01;
            Done=Steer(DeckAt({92.,P.Y,1.75}),true);break;
        }
        case EWalk::Fitting:Done=Fitting(Step);break;
        case EWalk::Lift:Done=Lift(FCString::Atoi(*Step.Label));break;
        case EWalk::Eat:
            if(Phase==0){E=true;++Phase;}else if(Age>.7){Test.TestTrue(TEXT("Seated E consumes the served meal"),R.SavedState().Tray==EStationTray::Used);Done=true;}break;
        case EWalk::Stand:
            if(Phase==0){F=true;++Phase;}else if(Age>.7) {
                Test.TestTrue(TEXT("Rose onto assigned deck"),R.SavedState().Seat.IsNone() && Pawn.StationRegion()==Zone);
                Done=true;
            }break;
        case EWalk::LookOut:
            if(Phase==0){StartSpin=S.SpinRadians();SeatEye=S.WheelFrame().InverseTransformPosition(Pawn.GetActorLocation());++Phase;}
            Steer(Deck().TransformVectorNoScale(Age<2.?FVector(1.,-.32,.16):FVector(1.,.38,.08)),false,true);
            if(Age>4.2) {
                const FVector View=PC.PlayerCameraManager->GetCameraLocation();
                const FVector Sky=View+Deck().GetUnitAxis(EAxis::X)*840.;
                FHitResult Pane;
                Test.TestFalse(TEXT("Seated eye has a clear sight line through the lower pressure window"),
                    Pawn.GetWorld()->LineTraceSingleByChannel(Pane,View,Sky,ECC_Visibility));
                Test.TestTrue(TEXT("Window seat remains fixed during free look and rotation"),
                    FVector::Dist(SeatEye,S.WheelFrame().InverseTransformPosition(Pawn.GetActorLocation()))<.3 &&
                    FMath::Abs(FMath::FindDeltaAngleRadians(StartSpin,S.SpinRadians()))>.25);Done=true;
            }break;
        case EWalk::WaitJob: {
            const auto* D=R.Layout().Find(*Step.Label);
            const auto* Job=D?R.SavedState().Cycles.Find(D->Machine):nullptr;
            if(!Test.TestTrue(TEXT("Machine running on arrival"),Job && !Job->Paused)) {Leg=Route.Num();return false;}
            Done=R.Prompt(*D).Contains(TEXT("Read")) || R.Prompt(*D).Contains(TEXT("Take"));
            break;
        }
        case EWalk::Inventory:
            Test.TestTrue(TEXT("On foot from Crossline, claimed luggage, read a sample and collected a printed part"),
                 Pawn.StationRegion()==2 && R.SavedState().ClaimedCases==2 && R.SavedState().SpareSeals==1 &&
                 R.SavedState().Reports==1 && R.SavedState().Cycles.IsEmpty());
            Done=true;break;
        case EWalk::Finish:
            Test.TestTrue(TEXT("Uninterrupted route returned to the fixed Dock 01 with navigation HUD hidden"),
                 Pawn.StationRegion()==INDEX_NONE && Fixed.Equals(S.GetActorTransform(),.001) && !PC.GetHUD()->bShowHUD &&
                 Fixed.InverseTransformPosition(Pawn.GetActorLocation()).Y>17600.);
            Still=TEXT("return-dock");Done=true;break;
        }
        if(Done)Advance();
        if(DidSave && FParse::Param(FCommandLine::Get(),TEXT("ResidenceStopAtMeal")))Leg=Route.Num();
        Key(EKeys::W,Walking);Key(EKeys::F,F);Key(EKeys::E,E);
        if(Film || !Still.IsEmpty())FScreenshotRequest::RequestScreenshot(Step.Op==EWalk::Lift && Phase==6);
        return false;
    }
};
}
void EnqueueStationCityVisit(FAutomationTestBase& Test,ASurveyPawn& P,ASurveyOrbitalStation& S,bool Apron) {
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStationLifeWalk>(Test,P,S,true,Apron));
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationCityWalkTest,"StarProject.Orbit.StationCityWalk",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationCityWalkTest::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());if(!S || !P || !S->City->Ready())return false;
    P->TeleportDeveloper(S->GetActorTransform().TransformPosition(FVector(410,177,91.775)*100.),-S->GetActorRightVector());
    EnqueueStationCityVisit(*this,*P,**S,true);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoWalkTest,"StarProject.Orbit.GinkgoWalk",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoWalkTest::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());if(!S || !P || !S->City->Ready())return false;
    const bool Local=FParse::Param(FCommandLine::Get(),TEXT("AtCanal"));
    const auto Start=(Local?GinkgoStreet::Frame():MeridianHabitat::DeckFrame(0,0))*S->WheelFrame();
    if(!Local && FParse::Param(FCommandLine::Get(),TEXT("FromGarden"))){
        const auto Platform=MeridianCity::RailFrame(0.)*S->WheelFrame();
        P->TeleportDeveloper(Platform.TransformPosition({-429.,0.,175.}),-Platform.GetUnitAxis(EAxis::X));
    }else P->TeleportDeveloper(Start.TransformPosition(Local?GinkgoStreet::Eye()*100.:FVector(8720,0,175)),Start.GetUnitAxis(EAxis::X));
    S->Residence->Restore(FStationLifeState());
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStationLifeWalk>(*this,*P,**S,true,false,false,true));
    return true;
}
static bool StartUpperWalk(FAutomationTestBase& Test,bool Tea)
{
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());if(!S || !P || !S->City->Ready())return false;
    const auto Base=(Tea?GinkgoStreet::Frame(2):MeridianCity::RailFrame(0.))*S->WheelFrame();
    const FVector Start=Tea?FVector(3.219,-21.25,1.75):FVector(-5.612,.63,1.75);
    P->TeleportDeveloper(Base.TransformPosition(Start*100.),Base.GetUnitAxis(EAxis::X));
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FStationLifeWalk>(Test,*P,**S,true,false,false,false,false,false,Tea?EUpperVisit::Tea:EUpperVisit::Sky));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpperTeaWalk,"StarProject.Orbit.UpperWalk.Tea",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FUpperTeaWalk::RunTest(const FString&) {return StartUpperWalk(*this,true);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpperSkyWalk,"StarProject.Orbit.UpperWalk.Sky",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FUpperSkyWalk::RunTest(const FString&) {return StartUpperWalk(*this,false);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoExchangeTest,"StarProject.Orbit.GinkgoExchange",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoExchangeTest::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());if(!S || !P || !S->City->Ready())return false;
    S->Residence->Restore(FStationLifeState());S->City->RestoreLocal(0);
    const auto Start=GinkgoStreet::Frame()*S->WheelFrame();
    P->TeleportDeveloper(Start.TransformPosition(GinkgoStreet::Eye()*100.),Start.GetUnitAxis(EAxis::X));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStationLifeWalk>(*this,*P,**S,true,false,false,false,false,true));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGinkgoRideTest,"StarProject.Orbit.GinkgoRide",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGinkgoRideTest::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());if(!S || !P || !S->City->Ready())return false;
    FString Profile;
    if(FParse::Param(FCommandLine::Get(),TEXT("WestSave")) &&
       !FParse::Value(FCommandLine::Get(),TEXT("SurveyTestProfile="),Profile))return false;
    S->Residence->Restore(FStationLifeState());
    S->City->RestoreLocal(FParse::Param(FCommandLine::Get(),TEXT("WestCall"))?1:0);
    const auto Start=GinkgoStreet::Frame()*S->WheelFrame();
    P->TeleportDeveloper(Start.TransformPosition(FVector(11.6,GinkgoStreet::CommonsY,1.75-GinkgoStreet::ServiceDrop)*100.),Start.GetUnitAxis(EAxis::X));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStationLifeWalk>(*this,*P,**S,true,false,false,false,true));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationWorksWalkTest,"StarProject.Orbit.StationWorksWalk",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationWorksWalkTest::RunTest(const FString&) {
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());if(!S || !P || !S->City->Ready())return false;
    const auto Platform=MeridianCity::RailFrame(1.)*S->WheelFrame();
    P->TeleportDeveloper(Platform.TransformPosition({-1480,0,175}),-Platform.GetUnitAxis(EAxis::X));
    S->Residence->Restore(FStationLifeState());
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStationLifeWalk>(*this,*P,**S,true,false,true));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationLifeWalkTest,"StarProject.Orbit.StationLifeWalk",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationLifeWalkTest::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> S(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());if(!S || !P || !S->Residence->Ready())return false;
    P->TeleportDeveloper(S->GetActorTransform().TransformPosition(FVector(410,59,91.775)*100.),-S->GetActorRightVector());
    S->Residence->Restore(FStationLifeState());
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStationLifeWalk>(*this,*P,**S));return true;
}
#endif
