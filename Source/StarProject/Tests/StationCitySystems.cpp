#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../StationCity.h"
#include "../MeridianDistricts.h"
#include "../StationResidence.h"
#include "../SurveyMode.h"
#include "../SurveyOrbitalStation.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationCitySystems,"StarProject.Orbit.StationCitySystems",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationCitySystems::RunTest(const FString&)
{
    using namespace MeridianCity;
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> It(W);if(!It)return false;
    auto& S=**It;auto& City=*S.City;
    TestTrue(TEXT("Live chart contains actual system bodies and local transponder signals"),City.LiveAtlasBodies()>1 && City.LiveSignals()>0);
    double Area=0.;int Plots=0;
    TSet<FString> Models,Quarters,Addresses;
    TMap<FIntVector,FString> Installed;
    auto Cell=[](const FVector& P) {
        return FIntVector(FMath::RoundToInt(P.X*.01),FMath::RoundToInt(P.Y*.01),FMath::RoundToInt(P.Z*.01));
    };
    FString CSV=TEXT("mesh,x_axis_cm,y_wheel_cm,z_wheel_cm,roof_m2\n");
    for(const auto& G:City.Districts) {
        UStaticMesh* Model=G->GetStaticMesh();if(!TestNotNull(TEXT("Cooked street module"),Model))continue;
        const auto Size=Model->GetBoundingBox().GetSize()*.01;
        Models.Add(Model->GetName());
        for(int I=0;I<G->GetInstanceCount();++I) {
            FTransform T;if(!G->GetInstanceTransform(I,T))continue;
            T=T*G->GetRelativeTransform();
            // The separately authored eave projects at most 1 cm beyond the
            // continuous roof. Subtract it from both sides and both ends.
            const auto Scale=T.GetScale3D().GetAbs();
            const double A=(Size.X-.02)*(Size.Y-.02)*Scale.X*Scale.Y;
            const auto P=T.GetLocation();Area+=A;++Plots;
            Installed.Add(Cell(P),Model->GetName());
            CSV+=FString::Printf(TEXT("%s,%.2f,%.2f,%.2f,%.4f\n"),*Model->GetName(),P.X,P.Y,P.Z,A);
        }
    }
    FString Schedule=TEXT("area,address,row,strip,quarter,program,model,ceiling_m\n");
    int Matched=0,Planned=0;
    MeridianDistricts::ForEachPlot([&](int Stop,int Bay,int Half,int Band,const MeridianDistricts::FLot& Lot,const FTransform& Pose) {
        const auto& B=MeridianDistricts::Buildings[Lot.Use];
        const FString Mesh=FString::Printf(TEXT("SM_%s%d"),B.Asset,Lot.Variant);
        Quarters.Add(Lot.Quarter);
        const auto* Actual=Installed.Find(Cell(Pose.GetLocation()));
        ++Planned;
        if(Actual && *Actual==Mesh)++Matched;
        const FString Address=FString::Printf(TEXT("%c,%02d,%c,%d"),Stop==1?'A':'B',
            FMath::Clamp(Bay+22,1,43),MeridianDistricts::RowCode(Bay,Half),Band);
        Addresses.Add(Address);
        Schedule+=FString::Printf(TEXT("%s,%s,%s,%s,%.2f\n"),*Address,Lot.Quarter,B.Front,Actual?**Actual:TEXT("missing"),Lot.Height());
    });
    TestEqual(TEXT("Unique building variants in the cooked scene"),Models.Num(),2*int(MeridianDistricts::Count));
    TestEqual(TEXT("All planned neighborhoods are represented"),Quarters.Num(),18);
    TestEqual(TEXT("Each parcel has one physical instance"),Plots,Planned);
    TestEqual(TEXT("Endcaps and street rows have unique wayfinding codes"),Addresses.Num(),Planned);
    TestEqual(TEXT("Each installed building matches its scheduled purpose"),Matched,Planned);
    for(int Stop:{1,2})for(int I=0;I<4;++I) {
        const StationLife::FBay Address{Stop,0,1};
        const auto* Seat=S.Residence->Layout().Find(Address.Key(TEXT("WAIT"),I));
        if(!TestNotNull(TEXT("Waiting hall seat"),Seat))continue;
        const auto Local=RailFrame(Stop-1).InverseTransformPosition(Seat->Seated)*.01;
        TestTrue(TEXT("Seat is inboard and clear of the central approach"),Local.X<-40. && FMath::Abs(Local.Y)>6.);
    }
    AddInfo(FString::Printf(TEXT("Programs in place: %d/%d plots, %d neighborhoods, %d models"),Matched,Planned,Quarters.Num(),Models.Num()));
    const double Habitat=2.*MeridianHabitat::FloorRadius*FMath::DegreesToRadians(2.*MeridianHabitat::HalfArc)*2.*MeridianHabitat::WindowX;
    // 15,000 m² conservatively includes the receiving/duty rooms, transfer
    // galleries, mezzanines, coach, platforms and public assembly walkways.
    const double Gross=Habitat+15000.;
    AddInfo(FString::Printf(TEXT("Covered non-overlapping built plots: %d, %.2f m2 / %.2f m2 = %.3f percent"),Plots,Area,Gross,100.*Area/Gross));
    TestTrue(TEXT("Built plots alone occupy more than 80 percent of the gross station interior"),Area/Gross>.80 && Area<=City.DistrictFootprint && Plots>0);
    FString Dir;FParse::Value(FCommandLine::Get(),TEXT("HabitatOutput="),Dir);FFileHelper::SaveStringToFile(CSV,*(Dir/TEXT("built-plots.csv")));
    if(!Dir.IsEmpty())FFileHelper::SaveStringToFile(Schedule,*(Dir/TEXT("neighborhoods.csv")));
    City.RestoreTrain(StopId(1));const FTransform A=City.TrainFrame();
    City.Advance(DwellSeconds+.1);City.Advance(GateSeconds+.1);
    TestTrue(TEXT("A missed train closes the boarding threshold and leaves"),City.Phase==ERailPhase::Running && !City.OpenAt(1));
    City.Advance(RideSeconds*.50);
    TestTrue(TEXT("Train physically travels around the gap between the halves"),FVector::Dist(A.GetLocation(),City.TrainFrame().GetLocation())>100000.);
    City.Call(1);City.Advance(RideSeconds);City.Advance(GateSeconds+.1);
    TestTrue(TEXT("Coach opens at the opposite named station"),City.OpenAt(2));
    City.Advance(14.25);City.Advance(GateSeconds+.1);City.Advance(RideSeconds+.1);City.Advance(GateSeconds+.1);
    TestTrue(TEXT("Calling after missing a train returns a boardable coach"),City.OpenAt(1) && A.Equals(City.TrainFrame(),.02));
    City.Depart();City.Call(1);City.Advance(GateSeconds+.1);
    TestTrue(TEXT("Leaving before departure and calling again reopens the correct platform"),City.OpenAt(1));
    APawn* Passenger=W->GetFirstPlayerController()->GetPawn();
    if(!Passenger)return false;
    const FVector Home=Passenger->GetActorLocation();
    for(int Stop:{1,2}) {
        City.RestoreTrain(StopId(Stop));
        const auto Platform=RailFrame(Stop-1)*S.WheelFrame();
        const auto Probe=Platform.TransformPosition({-221.,78.,175.});
        const auto Clear=Platform.TransformPosition({-407.,0.,175.});
        Passenger->SetActorLocation(Probe);
        City.Advance(DwellSeconds+.1);
        TestTrue(TEXT("Holding the threshold prevents automatic departure"),City.OpenAt(Stop) && City.Opening==1.);
        Passenger->SetActorLocation(Clear);
        City.Depart();City.Advance(.4);
        const double Partial=City.Opening;
        Passenger->SetActorLocation(Probe);
        City.Advance(.12);
        TestTrue(TEXT("Obstruction during closure smoothly reverses the leaf"),
            Partial<1. && City.Opening>Partial && City.Opening<1. && City.Phase==ERailPhase::Opening);
        City.Advance(.5);
        TestTrue(TEXT("Reopened without leaving the berth"),City.OpenAt(Stop) && City.TrainFrame().Equals(Platform,.01));
        Passenger->SetActorLocation(Clear);
        City.Depart();City.Advance(GateSeconds+.013);
        TestTrue(TEXT("Leaves at rest with doors secured"),City.CrosslineSpeed()<.001 && City.Phase==ERailPhase::Running && City.Opening==0.);
        City.Advance(RideSeconds-.026);
        TestTrue(TEXT("Brakes to rest before releasing the doors"),City.CrosslineSpeed()<.001 && City.Phase==ERailPhase::Running && City.Opening==0.);
        City.Advance(.024);City.Advance(GateSeconds);
        TestTrue(TEXT("No time lost across phase transitions"),City.OpenAt(3-Stop) && City.Fraction==2-Stop);
    }
    Passenger->SetActorLocation(Home);City.RestoreTrain(StopId(1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationCitySave,"StarProject.Orbit.StationCitySave",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationCitySave::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> It(W);
    auto* P=Cast<ASurveyPawn>(W->GetFirstPlayerController()->GetPawn());
    FString Site,File;
    if(!It||!P||!FParse::Value(FCommandLine::Get(),TEXT("CitySave="),Site)||!FParse::Value(FCommandLine::Get(),TEXT("CityStateFile="),File))return false;
    auto* S=*It;const auto Wheel=S->WheelFrame();
    if(Site==TEXT("Garden")) {
        const auto* D=S->Residence->Layout().Find(TEXT("A22E/GARDEN01"));if(!D)return false;
        P->TeleportDeveloper(Wheel.TransformPosition(D->Approach),Wheel.TransformVectorNoScale(D->Facing));
        P->BoardStationFrame(1);FString Reply;
        if(!TestTrue(TEXT("Enter the physical garden seat"),S->Residence->Use(*D,D->Approach,Reply)))return false;
        P->WheelEye=D->Seated;P->WheelHeading=D->Facing;
    } else if(Site==TEXT("Train")) {
        auto& C=*S->City;C.RestoreTrain(MeridianCity::StopId(1));C.Depart();C.Advance(1.5);C.Advance(32.);
        const auto Train=C.TrainFrame();
        P->TeleportDeveloper(Train.TransformPosition({35,-240,175}),-Train.GetUnitAxis(EAxis::X));
        P->BoardStationFrame(MeridianCity::PassengerRegion);
        TestTrue(TEXT("Saved during genuine motion toward Kiln Market"),C.Phase==MeridianCity::ERailPhase::Running && C.Fraction>.15 && C.Fraction<.8);
    } else if(Site==TEXT("Works")) {
        auto& R=*S->Residence;
        const auto* Press=R.Layout().Find(TEXT("B23-S3/Workshop2"));
        const auto* Belt=R.Layout().Find(TEXT("B/TRANSFER/1"));
        const auto* Scanner=R.Layout().Find(TEXT("B22-N3/Assay2"));
        if(!Press || !Belt || !Scanner)return false;
        R.Restore(FStationLifeState());
        P->TeleportDeveloper(Wheel.TransformPosition(Press->Approach),Wheel.TransformVectorNoScale(Press->Touch-Press->Approach));
        P->BoardStationFrame(2);FString Reply;
        if(!R.Use(*Press,Press->Approach,Reply) || !R.Use(*Belt,Belt->Approach,Reply))return false;
        R.Advance(2.5,P->GetActorLocation());
        if(!R.Use(*Press,Press->Approach,Reply) || !R.Use(*Scanner,Scanner->Approach,Reply))return false;
        R.Advance(3.,P->GetActorLocation());
    } else if(Site==TEXT("Yard")) {
        const auto Yard=MeridianCity::YardFrame()*Wheel;
        P->TeleportDeveloper(Yard.TransformPosition(FVector(177.,10.,1.75)*100.),Yard.GetUnitAxis(EAxis::X));
        P->BoardStationFrame(2);
    } else return false;
    P->Pitch=8.;P->PublishStationEye();
    const auto E=P->WheelEye,H=P->WheelHeading;
    const auto Result=FString::Printf(TEXT("%.9f %.9f %.9f %.9f %.9f %.9f %.9f"),E.X,E.Y,E.Z,H.X,H.Y,H.Z,P->Pitch);
    TestTrue(TEXT("Wrote named route checkpoint through the player's save system"),P->WriteCheckpoint());
    TestTrue(TEXT("Recorded actual local eye and free-look orientation"),FFileHelper::SaveStringToFile(Result,*File));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStationCityRestart,"StarProject.Orbit.StationCityRestart",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FStationCityRestart::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();TActorIterator<ASurveyOrbitalStation> It(W);auto* PC=W->GetFirstPlayerController();
    auto* P=Cast<ASurveyPawn>(PC->GetPawn());FString Site,File,Row;
    if(!P||!It||!FParse::Value(FCommandLine::Get(),TEXT("CitySave="),Site)||!FParse::Value(FCommandLine::Get(),TEXT("CityStateFile="),File)||
       !FFileHelper::LoadFileToString(Row,*File))return false;
    TArray<FString> Field;Row.ParseIntoArrayWS(Field);if(Field.Num()!=7)return false;
    const FVector Eye(FCString::Atod(*Field[0]),FCString::Atod(*Field[1]),FCString::Atod(*Field[2]));
    const FVector Heading(FCString::Atod(*Field[3]),FCString::Atod(*Field[4]),FCString::Atod(*Field[5]));
    auto* S=*It;
    for(int Pass=0;Pass<2;++Pass) {
        TestTrue(TEXT("Explicit reload selects a valid checkpoint generation"),P->ContinueCheckpoint());
        TestTrue(TEXT("Local eye and view survive the process restart"),(Eye-P->WheelEye).Length()<.20 && P->WheelHeading.Dot(Heading)>.99999 && FMath::Abs(P->Pitch-FCString::Atod(*Field[6]))<.01);
        if(Site==TEXT("Garden"))TestTrue(TEXT("Named reading seat restored in rotating Habitat A"),P->StationRegion()==1 && S->Residence->SavedState().Seat==TEXT("A22E/GARDEN01"));
        if(Site==TEXT("Works")) {
            auto& R=*S->Residence;
            const auto& Jobs=R.SavedState().Cycles;
            const auto* Press=Jobs.Find(TEXT("B23-S3/Workshop2"));
            const auto* Belt=Jobs.Find(TEXT("B/TRANSFER/1"));
            const auto* Lab=Jobs.Find(TEXT("B22-N3/Assay2"));
            TestTrue(TEXT("Paused press, available baggage and scanning optics survive a game restart"),P->StationRegion()==2 &&
                Press && Press->Paused && Press->Seconds==2.5f && Belt && Belt->Seconds==5.5f &&
                Lab && !Lab->Paused && Lab->Seconds==3.f);
            const auto* Out=R.Layout().Find(TEXT("B/TRANSFER/1/OUT"));FString Reply;
            TestTrue(TEXT("Claimable once after reloading"),Out && R.Use(*Out,Out->Approach,Reply) &&
                R.SavedState().ClaimedCases==2 && !R.Use(*Out,Out->Approach,Reply));
        }
        if(Site==TEXT("Train"))TestTrue(TEXT("En-route save consistently resolves to the destination, inside the open coach"),P->StationRegion()==3 && S->City->OpenAt(2));
        if(Site==TEXT("Yard"))TestTrue(TEXT("Fixed bay address resolves to the assembly gallery on B"),P->StationRegion()==2 &&
            (MeridianCity::YardFrame()*S->WheelFrame()).InverseTransformPosition(P->GetActorLocation()).Equals(FVector(177.,10.,1.75)*100.,1.));
    }
    if(Site==TEXT("Garden")){
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Pressed,1.));
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>([this,S,P,PC]{
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Released,0.));
            TestTrue(TEXT("Real interaction stands from the restored seat"),S->Residence->SavedState().Seat.IsNone() && P->StationRegion()==1);
        },.20f));
    }
    return true;
}
#endif
