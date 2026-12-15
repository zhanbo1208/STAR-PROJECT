#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyFreight.h"
#include "../Logistics/LogisticsQuotes.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Misc/FileHelper.h"

void FSurveyFlightFixture::CompareCoasting(ASurveyPawn& Pilot,FAutomationTestBase& Test)
{
    // This isolated probe uses the two actual pawn paths, distinct from the
    // input-only freight voyage. Preserve the gameplay world around the probe.
    const auto PawnPose=Pilot.GetActorTransform(),ShipPose=Pilot.Ship->GetActorTransform();
    TGuardValue<bool> Occupied(Pilot.bFlying,false);
    TGuardValue<bool> Mode(Pilot.ShipModel.FreeFlight,false);
    TGuardValue<FVector> Velocity(Pilot.HullVelocity,FVector::ZeroVector);
    TGuardValue<FVector> Turn(Pilot.TurnRatesRadS,FVector::ZeroVector);
    TGuardValue<EDeckStatus> Status(Pilot.DeckStatus,EDeckStatus::Flight);
    TGuardValue<double> Speed(Pilot.FlightSpeedMS,0.);
    TGuardValue<double> Vertical(Pilot.VerticalSpeed,0.);
    TGuardValue<double> Roll(Pilot.RollRate,0.);
    const FVector Origin=ShipPose.GetLocation()+ShipPose.GetUnitAxis(EAxis::Z)*2000000.;
    const FQuat Attitude=ShipPose.GetRotation();
    for(bool Free : {false,true}) {
        Pilot.ShipModel.FreeFlight=Free;
        const FVector V=Free?FVector::ZeroVector:Attitude.RotateVector({12700.,-300.,2500.});
        auto Sample=[&](bool Seated) {
            Pilot.bFlying=Seated;
            Pilot.Ship->SetActorLocationAndRotation(Origin,Attitude);
            Pilot.HullVelocity=V;
            if(Seated)Pilot.FlyVessel(Origin,Attitude,{},.2);
            else Pilot.CoastVessel(.2);
            return FSurveyFlightState{Pilot.ShipPosition(),Pilot.HullVelocity};
        };
        const auto Seat=Sample(true),Coast=Sample(false);
        Test.TestTrue(TEXT("Seated and unoccupied paths integrate the same 200 ms"),
            Seat.PositionCm.Equals(Coast.PositionCm,.001) && Seat.VelocityCmPerSecond.Equals(Coast.VelocityCmPerSecond,.001));
        if(Free)Test.TestTrue(TEXT("Unoccupied free ship falls even when initially stationary"),
            Coast.VelocityCmPerSecond.Dot(Origin.GetSafeNormal()) < -10.*Pilot.EnvironmentAt(Origin).GravityMS2.Size());
    }
    // Independent full-load fixture. Keep the live contract and config intact.
    // Only this in-memory copy uses two 375 kg crates on the real port deck.
    auto Data=LogisticsQuotes::Load();
    if(Test.TestTrue(TEXT("Available cargo table"),Data.IsValid() && IsValid(Pilot.Freight))) {
        TGuardValue<FContractRuntime> CargoGuard(Pilot.Delivery,FContractRuntime{});
        auto Catalog=MakeShared<FJsonObject>(*Data);
        TArray<TSharedPtr<FJsonValue>> Types;
        for(const auto& Value:Data->GetArrayField(TEXT("cargo"))) {
            auto Type=MakeShared<FJsonObject>(*Value->AsObject());
            if(Type->GetStringField(TEXT("id"))==TEXT("MEC02"))Type->SetNumberField(TEXT("massKg"),375.);
            Types.Add(MakeShared<FJsonValueObject>(Type));
        }
        Catalog->SetArrayField(TEXT("cargo"),MoveTemp(Types));
        auto& Runtime=Pilot.Delivery;
        FString Message;
        const FString Id=TEXT("SP-0001"),Hub=TEXT("RF-01");
        const bool Ready=Runtime.Initialize(Pilot.Freight->Sites(),Catalog) &&
            Runtime.Act(EFreightAction::Accept,Id,Hub,true,{},Message);
        TArray<FString> Packages;
        if(Ready)for(const auto& Package:Runtime.Find(Id)->Cargo)Packages.Add(Package.Id);
        if(!Ready || !Runtime.Act(EFreightAction::Collect,Id,Hub,true,Packages,Message))
            Test.AddError(TEXT("Full-load fixture failed: ")+Message);
        else {
            Test.TestEqual(TEXT("Payload at rated capacity"),Runtime.LoadedKg(),750.,.001);
            Pilot.ShipModel.FreeFlight=false;Pilot.bFlying=true;
            const FVector Up=ShipPose.GetUnitAxis(EAxis::Z);
            for(int Rate:{120,60,30,15,0}) {
                Pilot.Ship->SetActorTransform(ShipPose);
                Pilot.DeckStatus=EDeckStatus::Landed;Pilot.HullVelocity=FVector::ZeroVector;
                auto Fly=[&](double Direction,double Duration) {
                    double T=0.;
                    for(int I=0;T<Duration-1.e-9;++I) {
                        const double Dt=FMath::Min(Duration-T,Rate?1./Rate:I==2?.2:1./60.);
                        Pilot.FlyVessel(Pilot.ShipPosition(),Attitude,{{0.,0.,Direction},{},false,true},Dt);
                        T+=Dt;
                    }
                };
                Fly(1.,1.);
                const double Rise=(Pilot.ShipPosition()-ShipPose.GetLocation()).Dot(Up);
                Test.TestTrue(TEXT("Lift all skids at capacity"),!Pilot.IsShipLanded() && Rise>235.);
                Test.TestEqual(TEXT("Precision climb under full load in cm/s"),Pilot.HullVelocity.Dot(Up),250.,.01);
                Fly(0.,.3);
                Test.TestTrue(TEXT("Stabilize at capacity"),Pilot.HullVelocity.IsNearlyZero(.001));
                Fly(-1.,1.5);
                Test.TestTrue(TEXT("Full load lands on the port support"),Pilot.IsShipLanded() &&
                    FVector::Dist(Pilot.ShipPosition(),ShipPose.GetLocation())<4.);
                Test.AddInfo(FString::Printf(TEXT("Port deck, 750 kg, %d Hz, hitch %.1f s, rise %.3f cm, return error %.4f cm"),
                    Rate?Rate:60,Rate?0.:.2,Rise,FVector::Dist(Pilot.ShipPosition(),ShipPose.GetLocation())));
            }
        }
    }
    Pilot.SetActorTransform(PawnPose);Pilot.Ship->SetActorTransform(ShipPose);
    Pilot.PositionLandingGear(Pilot.GroundClearanceAt(ShipPose.GetLocation())-220.);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadResponseTest,"StarProject.Physics.LoadResponse",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLoadResponseTest::RunTest(const FString&)
{
    using namespace SurveyFlight;
    auto* PC=GEngine->GameViewport->GetWorld()->GetFirstPlayerController();
    auto* Pilot=Cast<ASurveyPawn>(PC->GetPawn());
    if(!TestNotNull(TEXT("Live flight consumer"),Pilot))return false;
    FSurveyFlightFixture::CompareCoasting(*Pilot,*this);
    FShipModel Model=FShipModel::Load();
    Model.FreeFlight=false;
    FSurveyEnvironment Vacuum;
    const FCommand Boost{FVector::XAxisVector,{},true,false};
    const FCommand Brake{{},FVector::XAxisVector};
    FString Csv=TEXT("payload_kg,mass_kg,fps,slow_s,acceleration_ms2,thrust_n,gravity_n,drag_n,to_205_s,from_350_m,reverse_n,roll_accel_rad_s2\n");
    double PreviousTime=0.,PreviousStop=0.,PreviousRoll=DBL_MAX;
    for (double Payload : {0.,60.,375.,750.})
    {
        double ReferenceTime=0.,ReferenceStop=0.;
        const double Mass=Model.Mass(Payload);
        const auto A=Integrate(Model,Payload,Vacuum,FQuat::Identity,{},Boost,.1);
        const double Acceleration=A.VelocityMS.X/.1;
        TestEqual(TEXT("Constant empty-hull boost force"),A.ThrustN.X,Model.DryMassKg*330.,.05);
        TestTrue(TEXT("Acceleration follows F/m within one percent"), FMath::Abs(Acceleration*Mass/A.ThrustN.X-1.)<.01);
        FVector Rates=FVector::ZeroVector;
        Turn(Model,Payload,Rates,{},-1,false,.01);
        TestTrue(TEXT("A centred payload increases roll inertia"),Rates.X>0. && Rates.X<PreviousRoll);
        PreviousRoll=Rates.X;
        for (int Hz : {120,60,30,15,0})
        {
            double Time=0.,Crossing=0.,Distance=0.,Reverse=0.;
            FVector V=FVector::ZeroVector;
            for (int I=0; I<400 && !Crossing; ++I)
            {
                const double Dt=Hz ? 1./Hz : I==2 ? .2 : 1./60.;
                const auto S=Integrate(Model,Payload,Vacuum,FQuat::Identity,V,Boost,Dt);
                if (S.VelocityMS.X>=205.) Crossing=Time+Dt*(205.-V.X)/(S.VelocityMS.X-V.X);
                Time+=Dt;
                V=S.VelocityMS;
            }
            V=FVector(350.,0.,0.);
            for (int I=0; I<800 && V.X>.00001; ++I)
            {
                const double Dt=Hz ? 1./Hz : I==2 ? .2 : 1./60.;
                const auto S=Integrate(Model,Payload,Vacuum,FQuat::Identity,V,Brake,Dt);
                if (I==0) Reverse=-S.ThrustN.X;
                Distance+=S.TravelM.X;
                V=S.VelocityMS;
            }
            if (Hz==120)
            {
                TestTrue(TEXT("Increasing payload lengthens acceleration and stop"),Crossing>PreviousTime && Distance>PreviousStop);
                PreviousTime=ReferenceTime=Crossing;
                PreviousStop=ReferenceStop=Distance;
            }
            TestTrue(TEXT("Stop reached without reversing on opposing keys"),V.IsNearlyZero(1.e-5));
            TestTrue(TEXT("Frame rate and 200 ms hitch stay within two percent"),
                FMath::Abs(Crossing/ReferenceTime-1.)<.02 && FMath::Abs(Distance/ReferenceStop-1.)<.02);
            Csv+=FString::Printf(TEXT("%.1f,%.1f,%d,%.1f,%.8f,%.4f,%.4f,%.4f,%.9f,%.9f,%.4f,%.9f\n"),
                Payload,Mass,Hz?Hz:60,Hz?0.:.2,Acceleration,A.ThrustN.X,A.GravityN.Size(),A.DragN.Size(),
                Crossing,Distance,Reverse,Rates.X/.01);
        }
        AddInfo(FString::Printf(TEXT("Payload %.0f kg, acceleration %.4f m/s2, 205 m/s %.6f s, stop %.4f m"),
            Payload,Acceleration,ReferenceTime,ReferenceStop));
    }
    FSurveyEnvironment Air;
    Air.Air=SurveyAtmosphere::Sample(SurveyAtmosphere::GetPlanet(0),0.);
    Air.GravityMS2={0.,0.,-Air.Air.GravityMS2};
    Air.WindMS={0.,15.,0.};
    const auto Hover=Integrate(Model,750.,Air,FQuat::Identity,{}, {},1.);
    TestTrue(TEXT("Full load can hold altitude in a crosswind"),Hover.VelocityMS.IsNearlyZero(1.e-7));
    const auto Fine=Integrate(Model,750.,Air,FQuat::Identity,{},{FVector::ZAxisVector,{},true,true},1.);
    TestEqual(TEXT("Full load retains 2.5 m/s precision mode"),Fine.VelocityMS.Z,2.5,1.e-6);
    Model.FreeFlight=true;
    const FVector V(10.,-9.,1.);
    const auto Drift=Integrate(Model,750.,Vacuum,FQuat::Identity,V,{},.2);
    TestTrue(TEXT("Zero net force preserves full velocity"),Drift.VelocityMS.Equals(V,1.e-9) && Drift.TravelM.Equals(.2*V,1.e-9));
    Vacuum.GravityMS2={0.,0.,-3.};
    const auto Drop=Integrate(Model,750.,Vacuum,FQuat::Identity,{}, {},.2);
    TestEqual(TEXT("Gravity survives vacuum without thrust"),Drop.TravelM.Z,-.06,1.e-8);
    const auto Wind=Integrate(Model,750.,Air,FQuat::Identity,{}, {},.2);
    TestTrue(TEXT("Free ship responds to wind and gravity at zero initial speed"),
        Wind.ThrustN.IsZero() && Wind.VelocityMS.Y>0. && Wind.VelocityMS.Z<0.);
    const auto Thrust=Integrate(Model,0.,Vacuum,FQuat::Identity,{},{FVector(1.,1.,1.),{},true,false},.1);
    TestTrue(TEXT("Full diagonal request shares the installed budget"),(Thrust.ThrustN/Model.MaxThrustN).Size()<=1.+1.e-8);
    FString Output;
    if(FParse::Value(FCommandLine::Get(),TEXT("PhysicsOutput="),Output))
        TestTrue(TEXT("Flight evidence"),FFileHelper::SaveStringToFile(Csv,*(Output/TEXT("load.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    return true;
}
#endif
