#include "MeridianExterior.h"
#include "SurveyPort.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"

namespace MeridianExterior
{
namespace
{
// Shared assets from OrbitsAndFlight, PR 21, aebd391. No guideway, train,
// station screen or transit material is installed by the district builder.
enum class EKind { Architecture, Fieldwork, Finish, Street, Hull };
struct FLayer
{
    const TCHAR* Name;
    EKind Kind;
    const TCHAR* Surface=nullptr;
    int32 CullMetres=0;
};
constexpr FLayer ExteriorSpecs[]={
    {TEXT("MeridianGallery"),EKind::Architecture},{TEXT("MeridianFinTower"),EKind::Architecture},
    {TEXT("MeridianRotunda"),EKind::Architecture},{TEXT("CityCrown"),EKind::Architecture},
    {TEXT("CityPodium"),EKind::Architecture},{TEXT("SkyGateCrown"),EKind::Architecture},
    {TEXT("DiagonalCrown"),EKind::Architecture},{TEXT("TerracedCrown"),EKind::Architecture},
    {TEXT("MeridianConservatory"),EKind::Architecture},{TEXT("MeridianAvenueBay"),EKind::Architecture},
    {TEXT("MaintenanceHangar"),EKind::Architecture},{TEXT("TerminalHall"),EKind::Architecture},
    {TEXT("SatellitePier"),EKind::Architecture},
    {TEXT("SunCourt"),EKind::Fieldwork},{TEXT("WeatherSpire"),EKind::Fieldwork},
    {TEXT("CourtStep"),EKind::Fieldwork,nullptr,680},
    {TEXT("CoreSortingHall"),EKind::Fieldwork},{TEXT("TransferHangar"),EKind::Fieldwork},
    {TEXT("CrossDock"),EKind::Fieldwork},{TEXT("PressureWorks"),EKind::Fieldwork},
    {TEXT("StackCourt"),EKind::Fieldwork},{TEXT("MaterialRecovery"),EKind::Fieldwork},
    {TEXT("TransferWorks"),EKind::Fieldwork},{TEXT("FreightSlip"),EKind::Fieldwork,nullptr,1600},
    {TEXT("DistrictHeader"),EKind::Fieldwork,nullptr,1800},{TEXT("CoolingCourt"),EKind::Fieldwork,nullptr,1800},
    {TEXT("SenderBay"),EKind::Fieldwork,nullptr,1600},{TEXT("DryCooler"),EKind::Fieldwork,nullptr,1400},
    {TEXT("ApronGrate"),EKind::Fieldwork,nullptr,220},{TEXT("ApronInterceptor"),EKind::Fieldwork,nullptr,220},
    {TEXT("TowerLouvres"),EKind::Fieldwork},{TEXT("HangarGuide"),EKind::Fieldwork},
    {TEXT("CoreReceiver"),EKind::Fieldwork,nullptr,440},{TEXT("ShoreService"),EKind::Fieldwork,nullptr,410},
    {TEXT("PublicCanopy"),EKind::Fieldwork,nullptr,1300},{TEXT("FirstArcade"),EKind::Fieldwork,nullptr,1300},
    {TEXT("WashArcade"),EKind::Fieldwork,nullptr,1300},{TEXT("SpoolMart"),EKind::Fieldwork,nullptr,1300},
    {TEXT("RoadSlot"),EKind::Fieldwork,nullptr,165},{TEXT("RelayCabinet"),EKind::Fieldwork,nullptr,460},
    {TEXT("SurveyStand"),EKind::Fieldwork},{TEXT("LandingApron"),EKind::Fieldwork},
    {TEXT("EstateRoad"),EKind::Street,TEXT("M_EstateRoad")},
    {TEXT("DistrictCollision"),EKind::Hull},
    {TEXT("FacadeOxide"),EKind::Finish,TEXT("MI_OxidePrimer")},
    {TEXT("FacadeTeal"),EKind::Finish,TEXT("MI_GalleryTeal")},
    {TEXT("FacadeIvory"),EKind::Finish,TEXT("MI_ServiceIvory")},
    {TEXT("FacadeSteel"),EKind::Finish,TEXT("MI_MillSteel")},
    {TEXT("FacadeStone"),EKind::Finish,TEXT("MI_CastAggregate")},
    {TEXT("FacadeOchre"),EKind::Finish,TEXT("MI_CraneOchre")}
};

UMaterialInterface* Finish(const TCHAR* Name)
{
    const TCHAR* Dir=FCString::Strncmp(Name,TEXT("MI_"),3)==0?TEXT("SettlementArt/Finishes"):TEXT("Fieldwork");
    return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Survey/%s/%s"),Dir,Name));
}
void Bind(UHierarchicalInstancedStaticMeshComponent& Part,FName Name)
{
    auto Set=[&](FName Slot,const TCHAR* Material){
        const int Index=Part.GetMaterialIndex(Slot);
        if(Index!=INDEX_NONE)Part.SetMaterial(Index,Finish(Material));
    };
    if(Name=="MeridianAvenueBay"){
        Set("Precast",TEXT("M_PromenadeSlab")); Set("Carbon",TEXT("M_AvenueAsphalt"));
    }else if(Name=="MaintenanceHangar"){
        Set("Precast",TEXT("M_ServiceFloor"));
    }else if(Name=="LanternTower" || Name=="ObservatoryTower"){
        Set("SolarRibbon",TEXT("MI_GalleryTeal")); Set("PolarCeramic",TEXT("MI_ServiceIvory"));
        Set("Steel",TEXT("MI_MillSteel"));
    }else if(Name=="MeridianGallery" || Name=="MeridianFinTower" || Name=="MeridianRotunda" ||
         Name=="CityPodium" || Name=="CityCrown" || Name=="SkyGateCrown" || Name=="DiagonalCrown" ||
         Name=="TerracedCrown" || Name=="SunCourt" || Name=="WeatherSpire"){
        Set("Glazed",TEXT("M_WorkroomWindows")); Set("Limestone",TEXT("M_LimeBand"));
    }else if(Name=="TransferHangar" || Name=="CoreSortingHall" || Name=="CrossDock" ||
        Name=="PressureWorks" || Name=="TransferWorks" || Name=="MaterialRecovery" || Name=="StackCourt"){
        Set("CeramicLagging",TEXT("M_RollForm"));
        if(Name=="CoreSortingHall")Set("ServiceIvory",TEXT("M_RollForm"));
    }
}
}

void FKit::Add(FName Name,FVector P,FVector Scale,FQuat Rotation)
{
    FGroup& Group=Groups.FindChecked(Name);
    Group.Transforms.Emplace(Rotation,P*100.,Scale);
    if(Group.Component->NumCustomDataFloats)
        Group.Data.Append({Address.X,Address.Y,Address.Z});
}

void FKit::Box(FName Name,FVector Centre,FVector Size,double Yaw)
{
    Add(Name,Centre,Size,FRotator(0,Yaw,0).Quaternion());
}

void FKit::Install()
{
    for(auto& Pair:Groups){
        FGroup& G=Pair.Value;
        auto* Part=G.Component;
        if(G.Transforms.IsEmpty())continue;
        Part->AddInstances(G.Transforms,false,false,false);
        if(!G.Data.IsEmpty()){
            check(G.Data.Num()==Part->NumCustomDataFloats*G.Transforms.Num());
            static_cast<UInstancedStaticMeshComponent*>(Part)->SetCustomData(0,G.Transforms.Num()-1,G.Data,true);
        }
    }
}
}

void ASurveyPort::CreateExteriorLayers(UStaticMesh* Cube)
{
    using namespace MeridianExterior;
    for(const auto& Spec:MeridianExterior::ExteriorSpecs){
        auto* Part=CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Spec.Name);
        Part->SetupAttachment(RootComponent);
        Part->SetMobility(EComponentMobility::Static);
        Part->SetCanEverAffectNavigation(false);
        Part->ComponentTags.Add(TEXT("MeridianExterior"));
        const bool Solid=Spec.Kind==EKind::Hull || Spec.Kind==EKind::Street ||
            Part->GetFName()=="MeridianAvenueBay" || Part->GetFName()=="MaintenanceHangar";
        Part->SetCollisionProfileName(Solid?TEXT("BlockAll"):TEXT("NoCollision"));
        if(Solid)Part->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
        if(Spec.Surface || Spec.Kind==EKind::Hull)Part->SetStaticMesh(Cube);
        if(Spec.Kind==EKind::Hull){
            Part->SetHiddenInGame(true);Part->SetVisibility(false);
            Part->SetCastShadow(false);
        }
        if(Spec.CullMetres)Part->SetCullDistances(Spec.CullMetres*75,Spec.CullMetres*100);
    }
}

void ASurveyPort::BuildExteriors(TFunctionRef<double(double,double)> Grade)
{
    using namespace MeridianExterior;
    FKit Kit;
    auto InitLayer=[&](FName Name,int32 Channels){
        auto* Part=CastChecked<UHierarchicalInstancedStaticMeshComponent>(GetDefaultSubobjectByName(Name));
        DistrictGeometry.AddUnique(Part);
        Part->ClearInstances();
        Part->SetNumCustomDataFloats(Channels);
        Part->InstancingRandomSeed=int32(FCrc::StrCrc32(*Name.ToString())|1u);
        Kit.Groups.Add(Name).Component=Part;
        return Part;
    };
    for(const auto& Spec:MeridianExterior::ExteriorSpecs){
        auto* Part=InitLayer(Spec.Name,Spec.Kind==EKind::Finish || Spec.Kind==EKind::Hull?0:3);
        if(Spec.Surface)Part->SetMaterial(0,Finish(Spec.Surface));
        if(Spec.Kind==EKind::Architecture || Spec.Kind==EKind::Fieldwork){
            const TCHAR* Folder=Spec.Kind==EKind::Architecture?TEXT("Architecture"):TEXT("Fieldwork");
            const FString Path=FString::Printf(TEXT("/Game/Survey/%s/%s"),Folder,Spec.Name);
            auto* Model=LoadObject<UStaticMesh>(nullptr,*Path);
            if(!ensureMsgf(Model,TEXT("Missing Meridian exterior %s"),*Path))return;
            Part->SetStaticMesh(Model);
            Bind(*Part,Spec.Name);
        }
    }
    for(FName Name:{FName("LanternTower"),FName("ObservatoryTower")})Bind(*InitLayer(Name,0),Name);
    InitLayer("BlockDeck",6)->SetMaterial(0,Finish(TEXT("M_Terrace")));
    TArray<FString> Plan;
    const FString Path=FPaths::ProjectContentDir()/TEXT("SurveyData/MeridianDistricts.csv");
    if(!FFileHelper::LoadFileToStringArray(Plan,*Path) || Plan.Num()<2){
        UE_LOG(LogTemp,Error,TEXT("Missing Meridian street survey %s"),*Path);
        return;
    }
    // Civil survey from PR 21. Use a lot's own orientation, the actual local
    // terrain and the roof envelope of the active five-line elevated railway.
    for(int32 I=1;I<Plan.Num();++I){
        TArray<FString> Row;
        Plan[I].ParseIntoArray(Row,TEXT(","),false);
        if(!((Row.Num()==6 && Row[0]==TEXT("R")) || (Row.Num()==10 && Row[0]==TEXT("P")))){
            UE_LOG(LogTemp,Error,TEXT("Invalid Meridian survey row %d"),I+1);return;
        }
        auto Read=[&](int C){return FCString::Atod(*Row[C]);};
        const double East=Read(1),X=CityStation+East,Y=Read(2),W=Read(3),D=Read(4),Yaw=Read(5);
        if(Row.Num()==6){
            const double Top=Yaw>17.?.115:Yaw>10.?.085:.06;
            const FVector A(X,Y,Grade(X,Y)+Top-.27),B(CityStation+W,D,Grade(CityStation+W,D)+Top-.27);
            const double Span=(B-A).Size()+.08;
            Kit.Address=FVector3f(float(Span),float(Yaw),.15f);
            Kit.Add("EstateRoad",(A+B)*.5,{Span,Yaw,.54},(B-A).Rotation().Quaternion());
            continue;
        }
        const FQuat Bearing=FRotator(0.,Yaw,0.).Quaternion();
        const FVector U=Bearing.GetAxisX(),V=Bearing.GetAxisY();
        const FVector Extent=(U.GetAbs()*W+V.GetAbs()*D)*.5;
        if(InteriorParcel(X,Y,Extent.X+4.,Extent.Y+4.))continue;
        const int Use=FCString::Atoi(*Row[6]),Ward=FCString::Atoi(*Row[7]);
        const int Terrace=FCString::Atoi(*Row[8]),Lot=FCString::Atoi(*Row[9]);
        FRandomStream Lease(18432+Ward*5041+Terrace*101+Lot);
        const FVector Centre(X,Y,Grade(X,Y));
        auto Elevation=[&](const FVector& Offset){return Grade(X+Offset.X,Y+Offset.Y);};
        const double SlopeU=(Elevation(U*(W*.5))-Elevation(U*(-W*.5)))/W;
        const double SlopeV=(Elevation(V*(D*.5))-Elevation(V*(-D*.5)))/D;
        const FQuat Slope=FRotationMatrix::MakeFromXY(U+FVector(0,0,SlopeU),V+FVector(0,0,SlopeV)).ToQuat();
        double Highest=0.,Lowest=0.;
        for(int A=-1;A<=1;++A)for(int B=-1;B<=1;++B){
            const double DX=A*.5*W,DY=B*.5*D;
            const double Residual=Elevation(U*DX+V*DY)-Centre.Z-DX*SlopeU-DY*SlopeV;
            Highest=FMath::Max(Highest,Residual);Lowest=FMath::Min(Lowest,Residual);
        }
        const double Z=Centre.Z+Highest+.205,Depth=Highest-Lowest+1.25;
        const FVector Deck(X,Y,Z);
        auto Hub=[&](double E,double N,double Radius){
            return 1.-FMath::SmoothStep(0.,Radius,FMath::Sqrt(FMath::Square(East-E)+FMath::Square(Y-N)));
        };
        const double Core=Hub(210.,130.,1990.);
        const double Schools=Hub(-2044.,2264.,940.)+.78*Hub(2021.,-2144.,820.);
        const double Centres=Hub(-2597.,-2195.,1230.)+.92*Hub(2525.,2247.,1350.)+.78*Hub(-3180.,-485.,990.);
        const double Spine=1.-FMath::SmoothStep(120.,680.,FMath::Abs(Y));
        const double Radius=FMath::Sqrt(FMath::Square(East/4900.)+FMath::Square(Y/4470.));
        const double Fringe=FMath::SmoothStep(.71,1.07,Radius);
        const float Patina=.02f+.96f*FRandomStream(79*Ward+135*Terrace+Lot).GetFraction();
        const float Vintage=.65f*FRandomStream(73501+Ward*321).GetFraction()+.35f*FRandomStream(9350+Ward*217+Terrace*37).GetFraction();
        Kit.Address=FVector3f(float(Use)+Patina,Vintage,float(Fringe));
        const bool Foundry=Use==4,Service=Use==3,Court=Use==0,Science=Use==5;
        const bool Works=Foundry || Service || Fringe>.73;
        const bool Garden=(Use==1 || Science) && W>176. && D>159. && Lease.FRand()<.092 &&
            MetroRoofLimit(X,Y,128.)>Z+50.;
        bool Built=false;
        if(Garden){
            // The conservatory has a 136 m level foundation. Seat its entire
            // rim even when the terrace drops away from the uphill bearing.
            const double Step=68.*(FMath::Abs(SlopeU)+FMath::Abs(SlopeV));
            Kit.Add("FacadeStone",Deck-FVector(0,0,.31),{136.,136.,Step*2.+.8},Bearing);
            Kit.Add("MeridianConservatory",Deck+FVector(0,0,Step+.08),FVector::OneVector,Bearing);
            Kit.Add("DistrictCollision",Deck+FVector(0,0,Step+12.),{108.,108.,25.},Bearing);
            Built=true;
        }else{
            const int NX=Works?(W>302.?2:1):FMath::Clamp(FMath::RoundToInt(W/(Court?57.:81.)),1,4);
            const int NY=Foundry || Fringe>.61?1:FMath::Clamp(FMath::RoundToInt(D/(Service?109.:77.)),1,3);
            const double PitchX=W/NX,PitchY=D/NY,Setback=Foundry?.232:Service?.131:Court?.029:.065;
            const double Side=(Terrace&1)?1.:-1.;
            const double RowHeight=Lease.FRandRange(.71f,1.21f);
            for(int J=0;J<NY;++J)for(int K=0;K<NX;++K){
                if((K+J)>0 && Lease.FRand()<Fringe*.39)continue;
                Kit.Address.X=float(Use)+.04f+.92f*FMath::Frac(Patina+.227f*K+.164f*J);
                const double DX=(K+.5-.5*NX)*PitchX+PitchX*Lease.FRandRange(-.062f,.062f);
                const double DY=(J+.5-.5*NY)*PitchY+PitchY*(Side*Setback*.58+Lease.FRandRange(-.018f,.018f));
                const FVector P=Deck+U*DX+V*DY+FVector(0,0,DX*SlopeU+DY*SlopeV);
                const double Bw=FMath::Min(Works?177.:64.,PitchX*Lease.FRandRange(Court?.61f:.423f,Works?.738f:.685f));
                const double Bd=FMath::Min(Works?101.:74.,PitchY*Lease.FRandRange(Foundry?.34f:.475f,Foundry?.533f:.65f));
                const double Body=Foundry?14.:Service?22.:Court?35.:Science?43.:Use==2?52.:68.;
                const double Focus=Works?7.*Spine:Core*161.+Centres*135.+Schools*97.+Spine*49.;
                const double Desired=FMath::Clamp((Body+Focus)*RowHeight*Lease.FRandRange(.73f,1.19f)*(1.-.57*Fringe),10.,310.);
                const bool Round=!Works && (Science?Lease.FRand()<.58:!Court && Lease.FRand()<.115);
                const double Clearance=MetroRoofLimit(P.X,P.Y,.56*FMath::Sqrt(Bw*Bw+Bd*Bd)+10.);
                const double H=FMath::Min(Desired,Clearance-P.Z-16.);
                if(H<9.)continue;
                // A level footing catches the uphill wall. Its skirt extends through
                // the entire difference in height across the slab on the downhill side.
                const double Step=.5*(Bw*FMath::Abs(SlopeU)+Bd*FMath::Abs(SlopeV));
                const FVector Base=P+FVector(0,0,Step+.08);
                Kit.Add("FacadeStone",P-FVector(0,0,.3),{Bw+.6,Bd+.6,Step*2.+.8},Bearing);
                const FQuat Facing=Works && Side<0.?Bearing*FRotator(0.,180.,0.).Quaternion():Bearing;
                Kit.Building(Base,Bw,Bd,H,Round,Works,Facing);
                Built=true;
                // Small ancillary yards sit in the unbuilt strip on the road side of
                // the hall. Fit the whole footprint between its wall and the kerb.
                if(Works && NY==1 && PitchX>115.){
                    const double Room=.5*D+Side*DY-Bd*.5-13.;
                    const int Choice=FMath::Abs(Terrace+Ward*5+Lot*7+K)%5;
                    static const FName Utility[]={"DryCooler","CoolingCourt","FreightSlip","SenderBay","DistrictHeader"};
                    FGroup& YardGroup=Kit.Groups.FindChecked(Utility[Choice]);
                    const FBox Bounds=YardGroup.Component->GetStaticMesh()->GetBoundingBox();
                    const FVector Size=Bounds.GetSize()*.01;
                    if(Room<Size.Y || Size.X+14.>PitchX*.8)continue;
                    const FVector Yard=Deck+Slope.RotateVector({DX,-Side*(D*.5-6.-Size.Y*.5),0});
                    if(MetroRoofLimit(Yard.X,Yard.Y,Size.Size2D()+10.)<Yard.Z+Size.Z+2.)continue;
                    const FQuat Q=Side>0.?Slope:Slope*FRotator(0.,180.,0.).Quaternion();
                    Kit.Add(Utility[Choice],Yard-Q.RotateVector(FVector(Bounds.GetCenter().X,Bounds.GetCenter().Y,Bounds.Min.Z)*.01),FVector::OneVector,Q);
                    Kit.Add("DistrictCollision",Yard+Q.GetAxisZ()*(Size.Z*.42),Size*FVector(.92,.92,.84),Q);
                }
            }
        }
        if(!Built)continue;
        Kit.Address={float(W),float(D),float(Use)+Patina};
        Kit.Add("BlockDeck",Deck-Slope.GetAxisZ()*(Depth*.5),{W,D,Depth},Slope);
        Kit.Groups.FindChecked("BlockDeck").Data.Append({float(Fringe),
            float(FMath::Clamp(FMath::Sqrt(SlopeU*SlopeU+SlopeV*SlopeV)*25.,0.,1.)),(Terrace&1)?.75f:.25f});
    }
    Kit.Avenue(Grade);
    Kit.Airfield(*this,Grade);
    Kit.Install();
}


namespace MeridianExterior
{
void FKit::Building(FVector Base,double W,double D,double Height,bool Round,bool Works,const FQuat& Bearing)
{
    const uint32 Parcel=HashCombineFast(GetTypeHash(FMath::RoundToInt(Base.X*.37)),GetTypeHash(FMath::RoundToInt(Base.Y*.39)));
    const FVector Up=FVector::UpVector;
    auto Hull=[&](double Bottom,double Top,double Width,double Depth){
        Add("DistrictCollision",Base+Up*((Bottom+Top)*.5),{Width,Depth,Top-Bottom},Bearing);
    };
    if(Works){
        static const FName Factory[]={"CoreSortingHall","TransferHangar","CrossDock","PressureWorks",
                                      "TransferWorks","MaterialRecovery","StackCourt"};
        const int Zone=FMath::FloorToInt(Address.X);
        const int Choice=Zone==4?3+int(Parcel%4u):Zone==3?int(Parcel%3u):int(Parcel%7u);
        const FName Kind=Factory[Choice];
        // Size from each asset's actual eaves and loading apron, including the
        // asymmetrical roof on the sorting shed. Keep the dock to the road side.
        const FBox Bounds=Groups.FindChecked(Kind).Component->GetStaticMesh()->GetBoundingBox();
        const FVector Span=Bounds.GetSize()*.01;
        const FVector Scale(W/Span.X,D/Span.Y,(Height+7.8)/(Bounds.Max.Z*.01));
        const FVector Offset=Bounds.GetCenter()*Scale*FVector(.01,.01,0.);
        Add(Kind,Base-Bearing.RotateVector(Offset),Scale,Bearing);
        Hull(-.5,Height+4.2,W*.91,D*.79);
        return;
    }
    // Retain a few familiar Meridian landmark silhouettes above the new street
    // wall. Each sits on the same recessed shopfront and stepped threshold.
    const double Sx=W/36.,Sy=D/44.;
    Add("CityPodium",Base,{Sx,Sy,1.},Bearing);
    Add("CourtStep",Base,{Sx,Sy,1.},Bearing);
    if(Height>115. && Parcel%19u<2u){
        const bool Lantern=Parcel%19u==0u;
        Add(Lantern?"LanternTower":"ObservatoryTower",Base+Up*6.,
            {W/40.,D/44.,Height/(Lantern?180.:174.)},Bearing);
        Hull(-.25,6.,W,D);
        return;
    }
    const FName Profile=Round?"MeridianRotunda":(Parcel&1u)?"MeridianGallery":"MeridianFinTower";
    const int Floors=FMath::Clamp(FMath::RoundToInt(Height/15.2),1,20);
    const double Rise=Height/Floors;
    const int Upper=Floors>=3 && Parcel%11u>=6u?FMath::Clamp(FMath::RoundToInt(Floors*.27),1,Floors-1):0;
    double Scale=1.;
    for(int I=0;I<Floors-Upper;++I){
        const double Fraction=(I+.5)/Floors;
        Scale=Round?1.:Fraction>.81?.80:Fraction>.66?.92:1.;
        Add(Profile,Base+Up*(6.+I*Rise),{Sx*Scale,Sy*Scale,Rise/15.2},Bearing);
    }
    const double Top=6.+(Floors-Upper)*Rise;
    Hull(-.25,Top,W*.96,D*.97);
    if(Upper){
        const uint32 Block=HashCombineFast(GetTypeHash(FMath::FloorToInt(Base.X/535.)),GetTypeHash(FMath::FloorToInt(Base.Y/490.)));
        const uint32 Shape=(Parcel%3u==0u?Block:Parcel)%9u;
        const FName Roof=Shape<3?"SkyGateCrown":Shape<6?"TerracedCrown":Shape<8?"DiagonalCrown":"WeatherSpire";
        const bool Turn=((Block^(Parcel%7u==0u?8u:0u))&8u)!=0u;
        Add(Roof,Base+Up*Top,{Turn?D/36.:Sx,Turn?W/44.:Sy,(Upper*Rise+2.6)/(Shape==8?39.7:28.)},
            Bearing*FRotator(0.,Turn?90.:0.,0.).Quaternion());
        Hull(Top,Top+Upper*Rise,W*.74,D*.78);
    }else{
        const bool Garden=!Round && Parcel%3u!=0u;
        const double Plant=Garden?.84:Parcel%4u==0u?.45:Parcel%4u==1u?.78:1.;
        Add(Garden?"SunCourt":"CityCrown",Base+Up*Top,{Sx*Scale,Sy*Scale,Plant},Bearing);
    }
}

void FKit::Avenue(TFunctionRef<double(double,double)> Ground)
{
    // The MX centreline moves south near the civic platform. Interrupt the
    // two promenades here instead of lifting them through its undercroft.
    for(int I=-135;I<=135;++I){
        if(FMath::Abs(I)<=4)continue;
        const double X=ASurveyPort::CityStation+I*32.;
        for(int Side:{-1,1}){
            const double Y=Side*46.;
            const FVector East(1.,0.,(Ground(X+8.,Y)-Ground(X-8.,Y))/16.);
            const FVector North(0.,1.,(Ground(X,Y+6.)-Ground(X,Y-6.))/12.);
            const FQuat Slope=FRotationMatrix::MakeFromXY(East*Side,North*Side).ToQuat();
            const FVector P(X,Y,Ground(X,Y)+.035);
            const int Front=I*Side;
            Address={1.36f,.54f,.06f};
            auto Place=[&](FName Name,FVector Offset){
                Add(Name,P+Slope.RotateVector(Offset),FVector::OneVector,Slope);
            };
            Place("MeridianAvenueBay",FVector::ZeroVector);
            Place("RelayCabinet",{7.75,-8.8,.07});
            for(double Offset:{-12.,-4.,4.,12.})Place("RoadSlot",{Offset,-6.5,.087});
            if(FMath::Abs(Front+2)%17<3 || (Front>=6 && Front<=8))
                Place("PublicCanopy",{0.,0.,.07});
            // Place storefronts behind the 17 m service lane, skipping its
            // junctions. The surveyed lane is centred 93 m off the boulevard.
            if(FMath::Abs(I)>25 || FMath::Abs(Front)%5==0)continue;
            const double N=Side*110.;
            for(int J:{-1,1}){
                const double E=X+J*7.8;
                const auto& Streets=Groups.FindChecked("EstateRoad").Transforms;
                const bool AtJunction=Streets.ContainsByPredicate([&](const FTransform& Street){
                    const FVector Delta=Street.GetRotation().UnrotateVector(FVector(E,N,Street.GetLocation().Z*.01)-Street.GetLocation()*.01);
                    const FVector Size=Street.GetScale3D();
                    return FMath::Abs(Delta.X)<Size.X*.5+8.5 && FMath::Abs(Delta.Y)<Size.Y*.5+7.6;
                });
                if(AtJunction)continue;
                const FName Shop=J<0?"FirstArcade":Front%3?"SpoolMart":"WashArcade";
                const FVector Foot(E,N,Ground(E,N)+.02);
                const FQuat Facing=FRotator(0.,Side>0?0.:180.,0.).Quaternion();
                Add(Shop,Foot,{.91,1.,1.},Facing);
                Add("DistrictCollision",Foot+FVector(0,Side*2.,3.1),{J<0?12.:10.,8.,6.4},Facing);
            }
        }
    }
}
}

