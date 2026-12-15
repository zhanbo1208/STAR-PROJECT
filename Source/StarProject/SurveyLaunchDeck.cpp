#include "SurveyLaunch.h"
#include "SurveyMode.h"
#include "SurveyPort.h"
#include "Components/PointLightComponent.h"
#include "SurveyAtmosphereModel.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "CanvasItem.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace LaunchPanel
{
const FLinearColor Black(.004f,.006f,.005f,1.f), Green(.34f,.95f,.47f,1.f), Dim(.09f,.30f,.14f,1.f),
    Amber(.98f,.57f,.20f,1.f), Ink(.86f,.84f,.66f,1.f), Soft(.28f,.27f,.21f,1.f);
struct FInk
{
    UCanvas* C;
    void Line(double X,double Y,double U,double V,FLinearColor Col,float Weight=1.f) const
    { C->K2_DrawLine(FVector2D(X,Y),FVector2D(U,V),Weight,Col); }
    void Rect(double X,double Y,double W,double H,FLinearColor Col) const
    {
        FCanvasTileItem Item(FVector2D(X,Y),FVector2D(W,H),Col);
        Item.BlendMode=SE_BLEND_Opaque;C->DrawItem(Item);
    }
    void Text(double X,double Y,const FString& S,FLinearColor Col,float Scale=.84f,bool Centre=false) const
    {
        if(!GEngine || S.IsEmpty())return;
        FCanvasTextItem Item(FVector2D(X,Y),FText::FromString(S),GEngine->GetSmallFont(),Col);
        Item.Scale=FVector2D(Scale);Item.bCentreX=Centre;Item.bCentreY=true;
        Item.bOutlined=false;C->DrawItem(Item);
    }
    void Circle(double X,double Y,double R,FLinearColor Col) const
    {
        for(int I=0;I<64;++I)
        {const double A=I*UE_TWO_PI/64.,B=(I+1)*UE_TWO_PI/64.;
         Line(X+R*FMath::Sin(A),Y-R*FMath::Cos(A),X+R*FMath::Sin(B),Y-R*FMath::Cos(B),Col);}
    }
    void Radial(double X,double Y,double Angle,double Inner,double Outer,FLinearColor Col,float Weight=1.f) const
    {
        const double A=FMath::DegreesToRadians(Angle),S=FMath::Sin(A),N=-FMath::Cos(A);
        Line(X+Inner*S,Y+Inner*N,X+Outer*S,Y+Outer*N,Col,Weight);
    }
    void Bar(double X,double Y,double W,double H,const TCHAR* Name,double V) const
    {
        Text(X,Y+H*.5,Name,Green,1.06f);
        const double Left=X+49.,Span=W-92.;
        Line(Left,Y,Left+Span,Y,Dim);Line(Left,Y+H,Left+Span,Y+H,Dim);
        for(int I=0;I<24;++I)
            Rect(Left+I*Span/24.,Y+1,Span/24.-1.,H-2,V>double(I)/24.?Green:Dim*.45f);
        Text(X+W-37,Y+H*.5,FString::Printf(TEXT("%.0f"),V*100.),Green,1.02f);
    }
};
double Clamp01(double X){return FMath::Clamp(X,0.,1.);}
}

void ASurveyLaunch::InstallDeck(UStaticMeshComponent* Cabin)
{
    if(!Cabin || !GetWorld() || !GetWorld()->IsGameWorld())return;
    auto Bind=[Cabin](FName Slot)
    {
        int32 I=Cabin->GetMaterialIndex(Slot);
        if(I==INDEX_NONE && Cabin->GetStaticMesh())
            for(int32 N=0;N<Cabin->GetNumMaterials();++N)
                if(Cabin->GetMaterial(N) && Cabin->GetMaterial(N)->GetFName()==Slot){I=N;break;}
        return I==INDEX_NONE?nullptr:Cabin->CreateDynamicMaterialInstance(I);
    };
    auto* Displays=Bind(TEXT("M_DeckDisplay"));
    auto* Combiner=Bind(TEXT("M_DeckHud"));
    if(!Displays)return;
    Atlas=UCanvasRenderTarget2D::CreateCanvasRenderTarget2D(this,UCanvasRenderTarget2D::StaticClass(),1024,1024);
    if(!Atlas)return;
    Atlas->ClearColor=FLinearColor::Black;Atlas->bForceLinearGamma=true;Atlas->UpdateResourceImmediate();
    Atlas->OnCanvasRenderTargetUpdate.AddDynamic(this,&ASurveyLaunch::DrawDeck);
    Displays->SetTextureParameterValue(TEXT("DisplayAtlas"),Atlas);
    if(Combiner)Combiner->SetTextureParameterValue(TEXT("DisplayAtlas"),Atlas);
    Displays->SetScalarParameterValue(TEXT("Luminance"),1.65f);
    // The existing holographic HUD is mounted at the launch pilot's eye.
    if(Combiner)Combiner->SetScalarParameterValue(TEXT("Luminance"),0.f);
    Atlas->UpdateResource();
}

void ASurveyLaunch::UpdateInstruments(const ASurveyPawn& Pilot, const APlayerController& PC, float Dt)
{
    bool InHangar=false;
    if(Pilot.Port)
        for(int I=0; I<ASurveyPort::HangarCount; ++I)
            if(FVector::DistSquared(GetActorLocation(),Pilot.Port->PadPosition(I))<FMath::Square(4800.)) {InHangar=true;break;}
    for(auto* Light:ApronLights)
        if(Light->IsVisible()!=InHangar)Light->SetVisibility(InHangar);
    const bool Manual=Pilot.IsFlying() && !Pilot.NavigationPanel && !Pilot.QuantumHasControl() && Pilot.ClampedPort==INDEX_NONE;
    const double TargetMain=Manual && PC.IsInputKeyDown(EKeys::W)?(PC.IsInputKeyDown(EKeys::LeftShift)?1.:.66):0.;
    const double TargetLift=Manual && PC.IsInputKeyDown(EKeys::SpaceBar)?1.:0.;
    const double Pedal=Manual?int(PC.IsInputKeyDown(EKeys::D))-int(PC.IsInputKeyDown(EKeys::A)):0.;
    const double StickRoll=Manual?int(PC.IsInputKeyDown(EKeys::E))-int(PC.IsInputKeyDown(EKeys::Q)):0.;
    const double AmbientAir=FMath::Clamp(Data.AirKPa/101.325,0.,1.);
    Exhaust=FMath::FInterpConstantTo(Exhaust,TargetMain,Dt,TargetMain>Exhaust?4.5:3.3);
    LiftExhaust=FMath::FInterpConstantTo(LiftExhaust,TargetLift,Dt,5.);
    for(int Bank=0;Bank<2;++Bank)
    {
        const double P=Bank?LiftExhaust:Exhaust;
        for(int I=Bank?2:0;I<(Bank?6:2);++I)
        {
            auto* Jet=Jets[I];
            Jet->SetVisibility(P>.012);
            if(P<=.012) continue;
            if(!Glow[Bank])
            {
                Glow[Bank]=Jet->CreateDynamicMaterialInstance(0);
                if(Glow[Bank])
                    for(int J=I+1;J<(Bank?6:2);++J) Jets[J]->SetMaterial(0,Glow[Bank]);
            }
            // The mesh is a metre long at unit scale. Its root fits the 0.50 m nozzle radius.
            const double R=(Bank?.22:.63)*(.66+.34*FMath::Sqrt(P));
            const double Length=Bank?.24+2.45*P:.51+12.2*P;
            Jet->SetRelativeScale3D(FVector(Length,R,R));
        }
        if(Glow[Bank])
        {
            Glow[Bank]->SetScalarParameterValue(TEXT("Power"),P);
            Glow[Bank]->SetScalarParameterValue(TEXT("AmbientAir"),AmbientAir);
        }
    }
    const FRotator Angles[]={{-Pilot.MouseCue.Y*13.,Pilot.MouseCue.X*12.,StickRoll*16.},
        {-24.+48.*Exhaust,0.,0.},{-20.+40.*LiftExhaust,0.,0.},{10.*Pedal,0.,0.},{-10.*Pedal,0.,0.}};
    for(int I=0; I<5; ++I)
        Controls[I]->SetRelativeRotation(FMath::RInterpTo(Controls[I]->GetRelativeRotation(),Angles[I],Dt,14.f));

    NextPaint-=Dt;
    if(!Atlas || NextPaint>0. || (!Pilot.IsFlying() && !Pilot.InCabin() &&
        FVector::DistSquared(GetActorLocation(),Pilot.GetActorLocation())>FMath::Square(1800.)))return;
    NextPaint=Pilot.IsFlying()?.1:.35;
    const FVector Pos=GetActorLocation(),Up=(Pos-Pilot.PlanetCenterAt(Pos)).GetSafeNormal();
    const FVector Offset=Pilot.TargetPosition()-Pos;
    Data.Target=Pilot.TargetLabel(Pilot.VisibleDestination());
    Data.Heading=SurveyVessel::Heading(GetActorForwardVector(),GetActorRightVector(),Up);
    Data.Bearing=SurveyVessel::Bearing(Offset,Up);
    Data.RangeKm=Offset.Size()*.00001;
    Data.Main=Exhaust; Data.Lift=LiftExhaust; Data.Gear=Gear; Data.Stair=Stair;
    Data.Speed=Pilot.HullVelocity.Size()*.01;
    Data.Climb=Up.Dot(Pilot.HullVelocity)*.01;
    Data.Clearance=Pilot.GroundClearanceAt(Pos)*.01;
    Data.Pitch=FMath::RadiansToDegrees(FMath::Asin(GetActorForwardVector().Dot(Up)));
    Data.Bank=FMath::RadiansToDegrees(FMath::Atan2(-GetActorRightVector().Dot(Up),GetActorUpVector().Dot(Up)));
    Data.AirKPa=Pilot.ExteriorSample(Pos).PressurePa*.001;
    Data.CabinKPa=Pilot.AccessPose>0.f?Data.AirKPa:101.325;
    if(Pilot.ClampedPort!=INDEX_NONE) Data.Status=TEXT("DOCKED");
    else if(Pilot.QuantumHasControl()) Data.Status=TEXT("QUANTUM");
    else if(Pilot.IsShipLanded()) Data.Status=TEXT("LANDED");
    else if(Pilot.DeckStatus==EDeckStatus::AlignGear) Data.Status=TEXT("ALIGN GEAR");
    else if(Pilot.DeckStatus==EDeckStatus::Landing) Data.Status=TEXT("DESCENDING");
    else Data.Status=TEXT("FLIGHT");
    Atlas->FastUpdateResource();
}

// The faces on the physical panel share a 1024px atlas. Each gauge occupies
// a separate UV island, independent of the transparent flight projection.
void ASurveyLaunch::DrawDeck(UCanvas* Canvas,int32 Width,int32 Height)
{
    using namespace LaunchPanel;
    if(!Canvas || Width!=1024 || Height!=1024)return;
    const FInk P{Canvas};P.Rect(0,0,1024,1024,Black);
    const double Heading=Data.Heading;
    P.Text(12,17,TEXT("NAV"),Green,1.28f);P.Text(194,17,FString::Printf(TEXT("HDG %03d"),FMath::RoundToInt(Heading)%360),Green,1.10f);
    const double X=158,Y=154,R=109;
    P.Circle(X,Y,R,Dim);P.Circle(X,Y,R*.49,Dim*.40f);
    static const TCHAR* Compass[]={TEXT("N"),TEXT("E"),TEXT("S"),TEXT("W")};
    for(int I=0;I<72;++I)
    {
        const double A=5.*I-Heading;P.Radial(X,Y,A,I%6?(I%2?R-4:R-7):R-12,R,I%6?Dim:Green);
        if(I%6==0)
        {
            const double Rad=FMath::DegreesToRadians(A);
            const FString Label=I%18==0?FString(Compass[I/18]):FString::FromInt(5*I);
            P.Text(X+.79*R*FMath::Sin(Rad),Y-.79*R*FMath::Cos(Rad),Label,Green,.95f,true);
        }
    }
    P.Radial(X,Y,Data.Bearing-Heading,21,R-12,Amber,2.f);
    P.Line(X,Y-9,X-7,Y+7,Ink,2);P.Line(X,Y-9,X+7,Y+7,Ink,2);P.Line(X-7,Y+7,X+7,Y+7,Ink);
    P.Text(12,289,FString::Printf(TEXT("BRG %03.0f"),Data.Bearing),Green);
    P.Text(133,289,FString::Printf(TEXT("%.1f KM"),Data.RangeKm),Green);
    P.Text(332,17,TEXT("SURVEY LAUNCH"),Amber,1.25f);
    P.Line(332,40,622,40,Dim,2.f);
    P.Text(332,70,Data.Status,Green,1.65f);
    P.Text(332,119,FString::Printf(TEXT("ALT   %.0f M"),Data.Clearance),Green,1.3f);
    P.Text(332,155,FString::Printf(TEXT("SPD   %.1f M/S"),Data.Speed),Green,1.3f);
    P.Text(332,191,FString::Printf(TEXT("V/S   %+.1f M/S"),Data.Climb),Green,1.3f);
    P.Line(332,220,622,220,Dim,2.f);
    P.Text(332,248,TEXT("DESTINATION"),Amber);
    P.Text(332,283,Data.Target.Left(25),Green,1.f);
    P.Bar(648,10,241,13,TEXT("MAIN"),Data.Main);P.Bar(648,40,241,13,TEXT("LIFT"),Data.Lift);
    P.Bar(648,71,241,13,TEXT("GEAR"),Data.Gear);
    P.Text(648,122,Data.Status,Green,1.35f);
    P.Text(647,186,FString::Printf(TEXT("HDG %03.0f"),Data.Heading),Green,1.02f);
    P.Text(772,186,FString::Printf(TEXT("GS %.0f"),Data.Speed),Green,1.02f);
    P.Text(647,218,FString::Printf(TEXT("AGL %.0f M"),Data.Clearance),Green);
    P.Text(772,218,FString::Printf(TEXT("V/S %+.1f"),Data.Climb),Green);
    P.Text(8,335,TEXT("ENGINE"),Amber,1.0f);P.Bar(7,366,171,10,TEXT("MAIN"),Data.Main);
    P.Bar(7,407,171,10,TEXT("LIFT"),Data.Lift);
    P.Text(193,338,TEXT("U/C"),Green,.9f);P.Text(193,379,Data.Gear>.98?TEXT("DOWN"):Data.Gear<.02?TEXT("UP"):TEXT("TRAVEL"),Data.Gear>.98?Green:Amber);
    P.Text(193,418,FString::Printf(TEXT("STEP %.0f"),Data.Stair*100.),Green,.77f);
    static const TCHAR* Labels[]={TEXT("CAB"),TEXT("ATT"),TEXT("V/S"),TEXT("AGL"),TEXT("BANK"),TEXT("PITCH"),TEXT("HDG")};
    static const TCHAR* Units[]={TEXT("KPA"),TEXT(""),TEXT("M/S"),TEXT("M"),TEXT("DEG"),TEXT("DEG"),TEXT("DEG")};
    static const double Low[]={0.,-90.,-40.,0.,-90.,-90.,0.},High[]={120.,90.,40.,1000.,90.,90.,360.};
    const double Val[]={Data.CabinKPa-Data.AirKPa,Data.Pitch,Data.Climb,Data.Clearance,Data.Bank,Data.Pitch,Data.Heading};
    for(int I=0;I<7;++I)
    {
        const double C=I*128.+64.,V=576.;
        if(I==1)
        {
            const double Roll=FMath::DegreesToRadians(-Data.Bank),T=FMath::Clamp(Data.Pitch,-45.,45.)*.82;
            for(int J=-47;J<=47;++J)
            {
                const double Len=FMath::Sqrt(48.*48.-J*J),Cs=FMath::Cos(Roll),Sn=FMath::Sin(Roll);
                P.Line(C-Len*Cs-J*Sn,V-Len*Sn+J*Cs,C+Len*Cs-J*Sn,V+Len*Sn+J*Cs,
                    J<T?FLinearColor(.075f,.25f,.36f):FLinearColor(.34f,.16f,.059f),1.8f);
            }
            const double Cs=FMath::Cos(Roll),Sn=FMath::Sin(Roll);
            for(int J=-3;J<=3;++J)
            {
                const double PitchLine=T-J*9.1,Half=J==0?28.:(FMath::Abs(J)%2?7.:13.);
                if(FMath::Abs(PitchLine)>37.)continue;
                P.Line(C-PitchLine*Sn-Half*Cs,V+PitchLine*Cs-Half*Sn,
                       C-PitchLine*Sn+Half*Cs,V+PitchLine*Cs+Half*Sn,Ink,1.4f);
            }
            for(int Mark=-60;Mark<=60;Mark+=15)P.Radial(C,V,Mark,Mark%30?43.:40.,46.,Ink);
            P.Line(C-23,V,C-5,V,Ink,2);P.Line(C+5,V,C+23,V,Ink,2);
        }
        else
        {
            for(int J=0;J<=40;++J)P.Radial(C,V,-132.+264.*J/40.,J%5?48:43,52,J%5?Soft:Ink,1.3f);
            for(int J=0;J<5;++J)
            {
                const double A=FMath::DegreesToRadians(-132.+66.*J);
                P.Text(C+34*FMath::Sin(A),V-34*FMath::Cos(A),FString::FromInt(FMath::RoundToInt(FMath::Lerp(Low[I],High[I],J*.25))),Ink,.63f,true);
            }
            P.Radial(C,V,-132.+264.*Clamp01((Val[I]-Low[I])/(High[I]-Low[I])),-8,42,Ink,2.3f);
        }
        P.Text(C,V+22,Labels[I],Ink,.54f,true);
        if(I!=1)P.Text(C,V+33,Units[I],Ink,.43f,true);
    }
}

