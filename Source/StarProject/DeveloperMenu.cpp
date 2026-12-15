#include "SurveyMode.h"
#include "SurveyPort.h"
#include "CivicInterchange.h"
#include "SurveyRover.h"
#include "SurveyOrbitalStation.h"
#include "GinkgoStreet.h"
#include "StationCity.h"
#include "StationResidence.h"
#include "MeridianStationMesh.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
class SDeveloperPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SDeveloperPanel){} SLATE_ARGUMENT(ASurveyPawn*,Pilot) SLATE_ARGUMENT(ASurveyPort*,Port) SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Pilot=Args._Pilot;
        auto Root=SNew(SVerticalBox);
        auto Line=[&](const TCHAR* S){Root->AddSlot().AutoHeight().Padding(0,4)[SNew(STextBlock).Text(FText::FromString(S))];};
        Line(TEXT("Developer menu"));
        auto Actions=SNew(SHorizontalBox);
        auto Button=[&](const TCHAR* S,TFunction<FReply()> Fn){Actions->AddSlot().AutoWidth().Padding(2)[SNew(SButton).Text(FText::FromString(S)).OnClicked_Lambda(MoveTemp(Fn))];};
        Button(TEXT("Reset pilot + ship"),[this]{Pilot->ResetDeveloperPosition();Pilot->CloseNavigation();return FReply::Handled();});
        auto Load=[this](bool Previous){
            if(Pilot->ContinueCheckpoint(Previous))Pilot->CloseNavigation();
            else Message->SetText(FText::FromString(Previous?TEXT("No earlier valid checkpoint."):TEXT("No valid checkpoint.")));
            return FReply::Handled();};
        Button(TEXT("Load latest"),[Load]{return Load(false);});
        Button(TEXT("Roll back one save"),[Load]{return Load(true);});
        Root->AddSlot().AutoHeight()[Actions];
        Line(TEXT("Teleport on foot"));
        Root->AddSlot().AutoHeight()[SNew(SSearchBox).HintText(FText::FromString(TEXT("Find a station, floor or hangar")))
            .OnTextChanged_Lambda([this](const FText& Query){Refresh(Query.ToString());})];
        Root->AddSlot().FillHeight(1).Padding(0,4)[SAssignNew(List,SScrollBox)];
        Root->AddSlot().AutoHeight()[SAssignNew(Message,STextBlock)];
        Root->AddSlot().AutoHeight()[SNew(SButton).Text(FText::FromString(TEXT("Close   [Esc / F10]"))).OnClicked_Lambda([this]{Pilot->CloseNavigation();return FReply::Handled();})];
        auto* Port=Args._Port;
        if(Port){
            auto Add=[&](const FString& Name,const FVector& Eye,FVector Facing=FVector::ZeroVector){Destinations.Add({Name,Eye,Facing});};
            if (TActorIterator<ASurveyOrbitalStation> Station(Port->GetWorld()); Station) {
                const FTransform Frame=(*Station)->GetActorTransform();
                // Resolve the rotating destination on click, not when opening this menu.
                Destinations.Add({TEXT("Orbital station / Ginkgo Street"),GinkgoStreet::Eye()*100.,GinkgoStreet::Look(),*Station});
                Destinations.Add({TEXT("Orbital station / Ginkgo Local 01"),GinkgoStreet::LocalCarEye()*100.,
                    FVector(-1.,0.,-.091).GetSafeNormal(),*Station,true});
                for(int I=0;I<GinkgoStreet::Stops;++I)
                    Destinations.Add({FString::Printf(TEXT("Orbital station / L%02d %s platform"),I+1,GinkgoStreet::StopName(I)),
                        FVector(12.37,GinkgoStreet::CommonsY,1.75-GinkgoStreet::ServiceDrop)*100.,FVector::XAxisVector,*Station,false,I});
                // Store these as wheel-local poses. The menu can remain open through a full revolution.
                auto Visit=[&](const TCHAR* Name,const FTransform& Site,FVector At,FVector Aim) {
                    Destinations.Add({FString(TEXT("Orbital station / Tideport / "))+Name,
                        Site.TransformPosition(At*100.),Site.TransformVectorNoScale((Aim-At).GetSafeNormal()),*Station,false,INDEX_NONE});
                };
                Visit(TEXT("L02 Meridian Observatory"),GinkgoStreet::Frame(1),{11.43,-20.84,1.79},{9.76,-9.39,5.38});
                Visit(TEXT("L03 Orchard Court"),GinkgoStreet::Frame(2),{6.27,-19.47,1.79},{10.49,-8.89,2.54});
                Visit(TEXT("L04 Tidal Pools"),GinkgoStreet::Frame(3),{4.25,-18.14,1.79},{10.16,-9.43,2.86});
                Visit(TEXT("L05 Stillwater Bay"),GinkgoStreet::Frame(4),{6.68,-16.58,1.79},{10.45,-9.56,2.16});
                Visit(TEXT("A Glass Garden"),MeridianCity::RailFrame(0.),{-4.78,3.83,1.79},{-7.53,14.36,4.13});
                Visit(TEXT("B Kiln Market"),MeridianCity::RailFrame(1.),{-4.78,3.83,1.79},{-7.92,14.36,2.81});
                Visit(TEXT("Lantern Court"),MeridianHabitat::DeckFrame(0.,0.),{74.46,-4.75,1.79},{63.54,4.03,6.13});
                Visit(TEXT("Keel Yard"),MeridianCity::YardFrame(),{112.93,-32.76,1.81},{203.,2.,10.});
                auto Fixed=[&](const TCHAR* Name,FVector At,FVector Aim) {
                    Add(FString(TEXT("Orbital station / Tideport / "))+Name,Frame.TransformPosition(At*100.),
                        Frame.TransformVectorNoScale((Aim-At).GetSafeNormal()));
                };
                Fixed(TEXT("Central Hall"),{424.29,44.2,91.82},{453.,51.,96.55});
                Fixed(TEXT("Dock 01 gallery"),{410.27,141.67,91.82},{408.17,131.58,92.43});
                Add(TEXT("Orbital station / Dock 01"),Frame.TransformPosition(
                    FVector(MeridianStation::PadCenterX,MeridianStation::PadCenterY,MeridianStation::DeckZ+1.75)*100.),
                    -(*Station)->GetActorRightVector());
            }
            Add(TEXT("Geological Exchange / survey desk"),Port->ExchangeFrame().TransformPosition({0,0,185.}));
            Add(TEXT("Civic express platform"),Port->StationExit(true),Port->GetActorRightVector());
            const FVector CivicEye(Port->CityStation,29.,Port->RailPoint(Port->Spans).Z+1.45);
            Add(TEXT("Civic Central / Concourse"),Port->GetActorTransform().TransformPosition(CivicEye*100.),
                Port->GetActorRightVector());
            if (TActorIterator<ASurveyRover> Rover(Port->GetWorld()); Rover)
            {
                FVector Eye;
                if ((*Rover)->FindExit(*Pilot, 1., Eye))
                    Add(TEXT("TR-06 / ground vehicle"), Eye, (*Rover)->DriverEye() - Eye);
            }
            Add(TEXT("Airport express platform"),Port->StationExit(false));
            for(int I=0;I<Port->Stops().Num();++I){
                const auto& Stop=Port->Stops()[I];
                Add(Stop.Network.ToString().StartsWith(TEXT("Metro"))?Stop.Network.ToString()+TEXT(" / ")+Stop.Label:Stop.Label,
                    Port->StopEye(I),MeridianCivic::IsBank(Stop.Network) || Stop.Label==TEXT("Civic station / lobby")?
                    Port->GetActorRightVector():FVector::ZeroVector);
                if(Stop.Label==TEXT("Trade skywalk")){
                    auto At=[&](FVector Offset){return Port->GetActorTransform().TransformPosition((Stop.Local+FVector(Offset.Y,Offset.X,Offset.Z)+FVector(0,0,1.75))*100.);};
                    Add(TEXT("Market arrival / skywalk entrance"),At({365.,0,0}),Port->GetActorRightVector());
                    const auto Street=Port->PromenadeRoute();
                    for(bool First:{true,false}){
                        const FVector Landing=First?Street[2]:Street[Street.Num()-3];
                        Add(First?TEXT("Exhibition Square"):TEXT("Assembly Garden"),
                            Port->GetActorTransform().TransformPosition((Landing+FVector(0,0,1.75))*100.));
                    }
                    Add(TEXT("Meridian Exchange / trade dome"),At({580,0,0}));
                    Add(TEXT("Forum 01 / exhibitions"),At({475,-405,0}));
                    Add(TEXT("Forum 02 / assembly"),At({685,-405,0}));
                }
                if(Stop.Label==TEXT("West district / neighbourhood station"))
                    Add(TEXT("Medical services"),Port->GetActorTransform().TransformPosition((Stop.Local+FVector(-214,0,1.75))*100.));
            }
            for(int I=0;I<Port->HangarCount;++I){
                const FVector Pad=Port->PadPosition(I);
                Add(FString::Printf(TEXT("Hangar %02d"),I+1),Pad+Pad.GetSafeNormal()*175.-Port->GetActorForwardVector()*600.);
            }
        }
        ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(550).HeightOverride(432)
            [SNew(SBorder).Padding(16)[Root]]];
        Refresh(TEXT(""));
    }
    bool SupportsKeyboardFocus() const override{return true;}
    FReply OnPreviewKeyDown(const FGeometry& G,const FKeyEvent& E) override{
        if(E.GetKey()==EKeys::Escape || E.GetKey()==EKeys::F10){Pilot->CloseNavigation();return FReply::Handled();}
        return SCompoundWidget::OnPreviewKeyDown(G,E);
    }
private:
    void Refresh(const FString& Filter){
        if(!List)return;
        List->ClearChildren();
        for(const auto& Entry:Destinations){
            if(!Entry.Label.Contains(Filter))continue;
            const FVector Eye=Entry.Eye,Facing=Entry.Facing;const auto Rotor=Entry.Rotor;
            List->AddSlot()[SNew(SButton).Text(FText::FromString(Entry.Label)).OnClicked_Lambda([this,Eye,Facing,Rotor,Train=Entry.Train,Stop=Entry.Stop]{
                if(Rotor.IsValid()) {
                    const auto Anchor=Stop==INDEX_NONE?FTransform::Identity:GinkgoStreet::Frame(Stop);
                    const auto Frame=Anchor*(Train?FTransform(Rotor->City->WestLine.Rotation()):FTransform::Identity)*Rotor->WheelFrame();
                    Pilot->TeleportDeveloper(Frame.TransformPosition(Eye),Frame.TransformVectorNoScale(Facing));
                } else Pilot->TeleportDeveloper(Eye,Facing);
                Pilot->CloseNavigation();return FReply::Handled();})];
        }
    }
    TWeakObjectPtr<ASurveyPawn> Pilot;
    struct FDestination { FString Label; FVector Eye,Facing; TWeakObjectPtr<ASurveyOrbitalStation> Rotor{}; bool Train=false; int Stop=0; };
    TArray<FDestination> Destinations;
    TSharedPtr<SScrollBox> List;
    TSharedPtr<STextBlock> Message;
};
}
void ASurveyPawn::OpenDeveloperMenu()
{
    auto* PC=Cast<APlayerController>(GetController());
    auto* V=GetWorld()->GetGameViewport();
    if(!PC || !V || NavigationPanel)return;
    NavigationPanel=SNew(SDeveloperPanel).Pilot(this).Port(Port);
    V->AddViewportWidgetContent(NavigationPanel.ToSharedRef(),22);
    FInputModeUIOnly Mode;Mode.SetWidgetToFocus(NavigationPanel);PC->SetInputMode(Mode);PC->bShowMouseCursor=true;
}
void ASurveyPawn::CancelTransit()
{
    TravelTarget=INDEX_NONE;TravelTime=0.;bRiding=false;LiftBank=INDEX_NONE;bWalkOn=false;
    SetShaftView(false); WheelRegion=WestCoach=INDEX_NONE;
    if(IsValid(OrbitalStation) && OrbitalStation->Residence->Ready() && !OrbitalStation->Residence->SavedState().Seat.IsNone())
        OrbitalStation->Residence->Stand();
}
void ASurveyPawn::TeleportDeveloper(FVector Eye,FVector Facing)
{
    if(!Port || !IsValid(Ship) || Eye.ContainsNaN())return;
    if(bFlying || bInCabin){
        ClearBerth();
        const FVector Pad=Port->PadPosition(IsSurveyLaunch()?1:0),Up=Pad.GetSafeNormal();
        Ship->SetActorLocationAndRotation(Pad+Up*220.,FRotationMatrix::MakeFromZX(Up,Port->GetActorForwardVector()).Rotator());
        ParkOtherVessel(ParkedHangar);
        MouseBank=0.;
    }
    StopQuantum();
    HullVelocity=PersonVelocity=TurnRatesRadS=FVector::ZeroVector; RollRate=0.;
    CancelTransit();
    RefreshSkidContact();
    bFlying=false;bInCabin=false;JumpSpeed=0.;VerticalSpeed=0.;Pitch=0.;
    const auto Field=GravityAt(Eye);
    const FVector Up=Field.Zone==ESurveyGravity::Space?(Eye-PlanetCenterAt(Eye)).GetSafeNormal():Field.Up;
    Heading=FRotationMatrix::MakeFromZX(Up,Facing.IsNearlyZero()?Port->GetActorForwardVector():Facing).GetUnitAxis(EAxis::X);
    UpdateViewMount();
    SetActorLocationAndRotation(Eye,FRotationMatrix::MakeFromZX(Up,Heading).Rotator());
    if(Field.Region!=INDEX_NONE) {
        if(Field.Zone!=ESurveyGravity::Lift || !MeridianHabitat::FixedStop(OrbitalStation->LiftStop()))
            PersonVelocity=OrbitalStation->WheelVelocityAt(Eye);
        BoardStationFrame(Field.Region);
        if(Field.Zone==ESurveyGravity::Train && Field.Region==1)SyncLocalPassenger();
    }
    Report(TEXT("Teleported"));
}
void ASurveyPawn::ResetDeveloperPosition()
{
    if(!Port || !IsValid(Ship))return;
    ClearBerth();
    const FVector Pad=Port->PadPosition(IsSurveyLaunch()?1:0),Up=Pad.GetSafeNormal();
    TeleportDeveloper(Pad+Up*175.-Port->GetActorForwardVector()*600.);
    MouseBank=0.;
    Ship->SetActorLocationAndRotation(Pad+Up*220.,GetActorRotation());
    ParkOtherVessel(IsSurveyLaunch()?0:1);
    SetActorLocation(Pad+Up*175.+Ship->GetActorForwardVector()*Cabin().DoorX+Ship->GetActorRightVector()*(IsSurveyLaunch()?500.:-460.));
    bHatchOpen=bWingsExtended=false;
    AccessPose=WingDeployment=0.f;
    UpdateVesselMechanisms(0.f);
    RefreshSkidContact();
    Report(IsSurveyLaunch()?TEXT("Pilot and ship returned to Hangar 02"):TEXT("Pilot and ship returned to Hangar 01"));
}
