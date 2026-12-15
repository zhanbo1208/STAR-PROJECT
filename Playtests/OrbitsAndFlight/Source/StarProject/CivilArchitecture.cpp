#include "CivilArchitecture.h"
#include "SurveyArt.h"
#include "CivilShiftCrew.h"
#include "FieldworkDepth.h"
#include "SurveyPort.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
struct FMeshInstances
{
    TObjectPtr<UStaticMesh> Mesh;
    TArray<FTransform> Locations;
    TArray<float> Elevations;
    bool bFieldwork=false;
    bool bDepthOnly=false;
    bool bHasDepth=false;
    bool bCloseRange=false;
};

void UseAuthoredHull(UStaticMeshComponent& Part)
{
    const UBodySetup* Body=Part.GetStaticMesh()->GetBodySetup();
    if(Body && Body->AggGeom.ConvexElems.Num()>0)
    {
        Part.SetCollisionProfileName(TEXT("BlockAll"));
        Part.SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
    }
}

class FArchitectureBatch
{
public:
    bool Load(std::initializer_list<FName> Names,bool bFieldwork=false)
    {
        for(FName Name:Names)
        {
            const FString Label=Name.ToString();
            const FString Path=FString::Printf(TEXT("/Game/Survey/%s/%s.%s"),
                bFieldwork?TEXT("Fieldwork"):TEXT("Architecture"),*Label,*Label);
            FMeshInstances& Entry=Entries.Add(Name);
            Entry.bFieldwork=bFieldwork;
            Entry.Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
            if(!Entry.Mesh) return false;
        }
        return true;
    }

    // Program and age belong to the whole building. Storey lighting has a
    // separate per-instance seed so that stacked floors do not switch in unison.
    FVector3f Address=FVector3f(1.5f,.41f,.04f);
    void Add(FName Name,FVector Metres,FVector Scale=FVector::OneVector,FQuat Rotation=FQuat::Identity)
    {
        auto& Entry=Entries.FindChecked(Name);
        Entry.Locations.Emplace(Rotation,Metres*100.,Scale);
        Entry.Elevations.Append({Address.X,Address.Y,Address.Z});
    }

    // Register once, after placement has finished. Moving the source or
    // changing its grade now moves each depth instance by construction.
    void Project(FName Surface,FName Projection)
    {
        auto& Original=Entries.FindChecked(Surface);
        auto& Depth=Entries.FindChecked(Projection);
        check(Depth.Locations.IsEmpty() && !Original.bHasDepth);
        if(!Original.Mesh || !Depth.Mesh)return;
        Depth.Locations=Original.Locations;
        Depth.bDepthOnly=true;
        Depth.bCloseRange=Original.bCloseRange=(Surface==TEXT("PlatformEdge") || Surface==TEXT("StepLanding"));
        Original.bHasDepth=true;
    }

    // Project actual installed shells into each sloping loading yard before
    // installing the smaller service buildings. Dimensions on this pass are cm.
    void DressYards(const UHierarchicalInstancedStaticMeshComponent& Decks)
    {
        struct FEnvelope { FVector Origin; FVector Extent; FTransform Placement; };
        TArray<FEnvelope> Shells;
        for(const TCHAR* Key:{TEXT("TransferHangar"),TEXT("CoreSortingHall"),TEXT("CrossDock"),TEXT("MaterialRecovery"),
                              TEXT("StackCourt"),TEXT("PressureWorks"),TEXT("TransferWorks"),TEXT("CityPodium")})
        {
            const auto& Group=Entries.FindChecked(FName(Key));
            const auto Bounds=Group.Mesh->GetBoundingBox();
            for(const FTransform& T:Group.Locations)
                Shells.Add({Bounds.GetCenter(),Bounds.GetExtent(),T});
        }
        int32 Placed=0;
        double Shortest=1.e10;
        for(int32 I=0;I<Decks.GetInstanceCount();++I)
        {
            const float* Data=&Decks.PerInstanceSMCustomData[I*6];
            const int32 Use=FMath::FloorToInt(Data[2]);
            if(Use!=3 && Use!=4 && Data[3]<=.73f)continue;
            FTransform Deck;Decks.GetInstanceTransform(I,Deck);
            const FQuat Slope=Deck.GetRotation();
            const FVector Centre=Deck.GetLocation()+Slope.GetAxisZ()*(50.*Deck.GetScale3D().Z);
            const double X=Data[0]*50.,Y=Data[1]*50.;
            const double Side=Data[5]>.5f?1.:-1.;
            const FTransform Plane(Slope,Centre);
            const double Radius=FMath::Sqrt(X*X+Y*Y)+15000.;
            TArray<FBox2D,TInlineAllocator<16>> Reserved;
            auto Plan=[](const FVector& C,const FVector& E,const FTransform& Transform)
            {
                const FVector P=Transform.TransformPosition(C);
                const FVector D=Transform.TransformVector({E.X,0.,0.}).GetAbs()
                    +Transform.TransformVector({0.,E.Y,0.}).GetAbs()+Transform.TransformVector({0.,0.,E.Z}).GetAbs();
                return FBox2D(FVector2D(P-D),FVector2D(P+D));
            };
            for(const FEnvelope& Shell:Shells)
            {
                if(FVector::DistSquaredXY(Centre,Shell.Placement.GetLocation())>Radius*Radius)continue;
                const FBox2D R=Plan(Shell.Origin,Shell.Extent,Shell.Placement.GetRelativeTransform(Plane));
                if(R.Min.X<X && R.Max.X>-X && R.Min.Y<Y && R.Max.Y>-Y)Reserved.Add(R);
            }
            auto Mount=[&](FName Name,double East,double North,double Angle)
            {
                const FBox Bounds=Entries.FindChecked(Name).Mesh->GetBoundingBox();
                const FTransform Local(FRotator(0.,Angle,0.),FVector(East,North,0.));
                const FBox2D Foot=Plan(Bounds.GetCenter(),Bounds.GetExtent(),Local);
                double Spare=FMath::Min(X-FMath::Max(Foot.Max.X,-Foot.Min.X),Y-FMath::Max(Foot.Max.Y,-Foot.Min.Y));
                for(const auto& R:Reserved)
                {
                    const double Gap=FMath::Max(FMath::Max(Foot.Min.X-R.Max.X,R.Min.X-Foot.Max.X),
                                                FMath::Max(Foot.Min.Y-R.Max.Y,R.Min.Y-Foot.Max.Y));
                    Spare=FMath::Min(Spare,Gap);
                }
                // The access aisle reaches both the shoulders and the fire exit.
                if(Spare<525.)return false;
                const FTransform T=Local*Plane;
                Reserved.Add(Foot);Shortest=FMath::Min(Shortest,Spare);
                Add(Name,T.GetLocation()*.01,FVector::OneVector,T.GetRotation());
                ++Placed;
                return true;
            };
            const double Weather=FMath::Frac(Data[2]);
            const double Entrance=Side>0.?0.:180.;
            const bool Works=Use==4;
            const double Hand=Weather>.56?1.:-1.;
            const double Front=-Side*(Y-1880.);
            if(Weather>.11 && (Works || Use==3 || Weather>.46))
            {
                FName Loading=Works?TEXT("FreightSlip"):TEXT("SenderBay");
                if(!Mount(Loading,X*.44*Hand,Front,Entrance) && Weather<.84)
                    Mount(Loading,X*.22*Hand,Front,Entrance);
            }
            if(Weather>.23 || (Works && Data[3]<.63))
            {
                FName Service=(Works && Weather<.69)?TEXT("DistrictHeader"):
                    Weather>.64?TEXT("CoolingCourt"):TEXT("DryCooler");
                if(!Mount(Service,-X*.51*Hand,Front+Side*870.,Entrance))
                    Mount(Service,Hand*(X-1770.),Y*.37*Side,Entrance+90.);
            }
            if(Weather<.42 && Data[3]<.75)
                Mount(TEXT("DryCooler"),-Hand*(X-1590.),Side*Y*.15,Entrance-90.);
        }
        UE_LOG(LogTemp,Display,TEXT("District service yards %d, narrowest clear aisle %.2f m"),Placed,Shortest*.01);
    }

    void Install(AActor& Owner,int32 CullCm=0)
    {
        UMaterialInterface *Windows=nullptr,*Lime=nullptr,*MetalRoof=nullptr,*Paving=nullptr,*Asphalt=nullptr,*BayFloor=nullptr;
        UMaterialInterface *TrackBed=nullptr,*Sleepers=nullptr;
        for(auto& Pair:Entries)
        {
            if(Pair.Value.Locations.IsEmpty()) continue;
            auto* Part=NewObject<UHierarchicalInstancedStaticMeshComponent>(&Owner);
            Part->SetupAttachment(Owner.GetRootComponent());
            Part->SetMobility(Owner.GetRootComponent()->Mobility);
            Part->SetStaticMesh(Pair.Value.Mesh);
            Part->ComponentTags.Add(Pair.Value.bFieldwork?TEXT("Fieldwork"):TEXT("CivilArchitecture"));
            const bool Residential=Pair.Key==TEXT("MeridianGallery") || Pair.Key==TEXT("MeridianFinTower") ||
                Pair.Key==TEXT("MeridianRotunda") || Pair.Key==TEXT("CityPodium") ||
                Pair.Key==TEXT("SkyGateCrown") || Pair.Key==TEXT("TerracedCrown") ||
                Pair.Key==TEXT("DiagonalCrown") || Pair.Key==TEXT("CityCrown");
            const bool Atelier=Pair.Key==TEXT("TransferHangar") || Pair.Key==TEXT("CoreSortingHall") ||
                Pair.Key==TEXT("CrossDock") || Pair.Key==TEXT("MaterialRecovery") || Pair.Key==TEXT("StackCourt") ||
                Pair.Key==TEXT("PressureWorks") || Pair.Key==TEXT("TransferWorks");
            auto Finish=[&](FName SlotName,UMaterialInterface*& Surface,const TCHAR* Path)
            {
                const int32 Slot=Part->GetMaterialIndex(SlotName);
                if(Slot==INDEX_NONE)return;
                if(!Surface)Surface=LoadObject<UMaterialInterface>(nullptr,Path);
                if(Surface)Part->SetMaterial(Slot,Surface);
            };
            if(Pair.Key==TEXT("RailGuideway"))
            {
                Finish(TEXT("Precast"),TrackBed,TEXT("/Game/Survey/Fieldwork/M_TrackBed"));
                Finish(TEXT("Deck"),Sleepers,TEXT("/Game/Survey/Fieldwork/M_Graphite"));
                Part->InstancingRandomSeed=41937;
            }
            if(Pair.Key==TEXT("MaintenanceHangar"))
                Finish(TEXT("Precast"),BayFloor,TEXT("/Game/Survey/Fieldwork/M_ServiceFloor"));
            if(Pair.Key==TEXT("MeridianAvenueBay"))
            {
                Finish(TEXT("Precast"),Paving,TEXT("/Game/Survey/Fieldwork/M_PromenadeSlab"));
                Finish(TEXT("Carbon"),Asphalt,TEXT("/Game/Survey/Fieldwork/M_AvenueAsphalt"));
                Part->InstancingRandomSeed=1720381;
            }
            if(Pair.Key==TEXT("ValleyScarp") || Pair.Key==TEXT("WashRidge") || Pair.Key==TEXT("WindShelf"))
                Part->SetCullDistances(193000,256000);
            if(Pair.Key==TEXT("OldDivide"))Part->SetCullDistances(740000,940000);
            if(Pair.Key==TEXT("DarkParting") || Pair.Key==TEXT("BraidedFan"))Part->SetCullDistances(361000,548000);
            if(Pair.Key==TEXT("CrushedToe"))Part->SetCullDistances(15200,23800);
            if(Pair.Key==TEXT("AirsideGravel"))Part->SetCullDistances(3970,6550);
            if(Pair.Key==TEXT("SignalVerge"))Part->SetCullDistances(17700,27000);
            if(Pair.Key==TEXT("ShoreService") || Pair.Key==TEXT("CoreReceiver"))Part->SetCullDistances(27800,38400);
            if(Pair.Key==TEXT("RoadSlot"))Part->SetCullDistances(13000,16500);
            if(Pair.Key==TEXT("RelayCabinet"))Part->SetCullDistances(32000,48500);
            if(Pair.Key==TEXT("PublicCanopy"))Part->SetCullDistances(100000,131000);
            if(Residential)
            {
                Finish(TEXT("Glazed"),Windows,TEXT("/Game/Survey/Fieldwork/M_WorkroomWindows"));
                Finish(TEXT("Limestone"),Lime,TEXT("/Game/Survey/Fieldwork/M_LimeBand"));
            }
            if(Atelier)
            {
                Finish(TEXT("CeramicLagging"),MetalRoof,TEXT("/Game/Survey/Fieldwork/M_RollForm"));
                if(Pair.Key==TEXT("CoreSortingHall"))
                    Finish(TEXT("ServiceIvory"),MetalRoof,TEXT("/Game/Survey/Fieldwork/M_RollForm"));
            }
            const bool Pavement=Pair.Key==TEXT("SurveyStand") || Pair.Key==TEXT("FreightStand") ||
                Pair.Key==TEXT("LandingApron") || Pair.Key==TEXT("SatelliteApron");
            if(Pair.Key==TEXT("ApronGrate") || Pair.Key==TEXT("ApronInterceptor"))Part->SetCullDistances(12300,18700);
            if(Residential || Atelier || Pavement)
            {
                Part->InstancingRandomSeed=int32(FCrc::StrCrc32(*Pair.Key.ToString())|1u);
                Part->SetNumCustomDataFloats(3);
            }
            if(Pair.Key==TEXT("SideLanding") || Pair.Key==TEXT("PressureLoop") ||
                Pair.Key==TEXT("BasinManifold") || Pair.Key==TEXT("LoopThroat"))
                Part->SetCullDistances(300000,410000);
            if(Pair.Key==TEXT("RoadBend"))Part->SetCullDistances(30000,56000);
            if(Pair.Key==TEXT("RoadFeeder"))Part->SetCullDistances(161000,192000);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);
            UseAuthoredHull(*Part);
            if(CullCm) Part->SetCullDistances(CullCm*3/4,CullCm);
            if(Pair.Value.bDepthOnly)FieldworkDepth::Configure(*Part);
            if(Pair.Value.bHasDepth)Part->SetCastShadow(false);
            if(Pair.Value.bCloseRange)Part->SetCullDistances(24400,37000);
            Part->AddInstances(Pair.Value.Locations,false,false,false);
            if(Residential || Atelier || Pavement)
                static_cast<UInstancedStaticMeshComponent*>(Part)->SetCustomData(0,Part->GetInstanceCount()-1,Pair.Value.Elevations,true);
            Owner.AddInstanceComponent(Part);
            Part->RegisterComponent();
        }
    }

private:
    TMap<FName,FMeshInstances> Entries;
};

const FName Gallery(TEXT("MeridianGallery")),FinTower(TEXT("MeridianFinTower")),Rotunda(TEXT("MeridianRotunda"));
const FName Podium(TEXT("CityPodium")),Crown(TEXT("CityCrown")),Commons(TEXT("MeridianConservatory")),Beacon(TEXT("CivicBeacon"));
const FName Terminal(TEXT("TerminalHall")),Satellite(TEXT("SatellitePier")),Hangar(TEXT("MaintenanceHangar")),Rail(TEXT("RailGuideway"));
const FName Gate(TEXT("SkyGateCrown")),Terrace(TEXT("TerracedCrown")),Diagonal(TEXT("DiagonalCrown")),Avenue(TEXT("MeridianAvenueBay"));
const FName SortHall(TEXT("CoreSortingHall")),Transfer(TEXT("TransferHangar")),Court(TEXT("SunCourt")),Spire(TEXT("WeatherSpire"));
const FName Slip(TEXT("FreightSlip")),TankHeader(TEXT("DistrictHeader")),Steps(TEXT("CourtStep"));

const FName CrossDock(TEXT("CrossDock")),RecoveryBay(TEXT("MaterialRecovery")),StackCourt(TEXT("StackCourt"));
const FName QuarryTube(TEXT("QuarryTube")),Bent(TEXT("FlaredBent")),SampleLift(TEXT("SampleLift"));
const FName PressureWorks(TEXT("PressureWorks")),TransferWorks(TEXT("TransferWorks"));
const FName BendMarker(TEXT("RoadBend")),Feeder(TEXT("RoadFeeder"));
const FName AvenueCast(TEXT("AvenueOccluder")),Curb(TEXT("LoadingCurb"));
const FName Relay(TEXT("RelayCabinet")),Shade(TEXT("PublicCanopy")),SlotDrain(TEXT("RoadSlot"));
const FName Post(TEXT("FirstArcade")),Turnaround(TEXT("SpoolMart")),Wash(TEXT("WashArcade"));

bool InCity(const FVector& P)
{
    return FMath::Abs(P.X-ASurveyPort::CityStation)<5100. && FMath::Abs(P.Y)<4700.;
}

void AddBuilding(FArchitectureBatch& Batch,FVector Base,double W,double D,double Height,bool Round,const FQuat& Bearing)
{
    const int32 Floors=FMath::Clamp(FMath::RoundToInt(Height/15.2),1,20);
    const double ModuleHeight=Height/Floors;
    const double Sx=W/36.,Sy=D/44.;
    const uint32 Parcel=HashCombineFast(GetTypeHash(FMath::RoundToInt(Base.X*.37)),GetTypeHash(FMath::RoundToInt(Base.Y*.39)));
    // Loading walls face their open yard. These envelopes share the surveyed
    // footprint and height of the low, broad source volumes.
    if(!Round && (W>67. || (W>51. && D>45. && Height<23.)))
    {
        const int32 Zone=FMath::FloorToInt(Batch.Address.X);
        const bool Outer=Batch.Address.Z>.6f;
        const uint32 Choice=Parcel%10u;
        FName Model=SortHall;
        double Datum=19.58;
        const uint32 Support=(Parcel/10u)%11u;
        if((Zone==4 && Support<=2u) || (Outer && Support==0u)){Model=PressureWorks;Datum=26.59;}
        else if((Zone==3 && Support>=8u) || (Zone==4 && Support==10u)){Model=TransferWorks;Datum=24.64;}
        else if(Zone==4 && Choice<4u){Model=RecoveryBay;Datum=24.1;}
        else if(Zone==4 && Choice<7u){Model=StackCourt;Datum=19.5;}
        else if(Zone==3 && Choice<5u){Model=CrossDock;Datum=20.1;}
        else if(Choice>7u || (Outer && Choice<4u)){Model=Transfer;Datum=24.65;}
        else if(Outer && Choice==4u){Model=StackCourt;Datum=19.5;}
        else if(Outer && Choice==6u){Model=CrossDock;Datum=20.1;}
        Batch.Add(Model,Base,FVector(W/98.,D/59.,(Height+7.8)/Datum),Bearing);
        return;
    }
    const FName Facade=Round?Rotunda:(Parcel&1)?Gallery:FinTower;
    const int32 Upper=(Floors>=3 && Parcel%11u>=6u)?FMath::Clamp(FMath::RoundToInt(Floors*.27),1,Floors-1):0;
    Batch.Add(Podium,Base,FVector(Sx,Sy,1.),Bearing);
    Batch.Add(Steps,Base,FVector(Sx,Sy,1.),Bearing);
    for(int32 I=0;I<Floors-Upper;++I)
    {
        const double Fraction=(I+.5)/Floors;
        const double Setback=Round?1.:(Fraction>.81?.80:Fraction>.66?.92:1.);
        Batch.Add(Facade,Base+FVector(0.,0.,6.+I*ModuleHeight),FVector(Sx*Setback,Sy*Setback,ModuleHeight/15.2),Bearing);
    }
    if(Upper)
    {
        const uint32 Block=HashCombineFast(GetTypeHash(FMath::FloorToInt(Base.X/535.)),
                                           GetTypeHash(FMath::FloorToInt(Base.Y/490.)));
        const uint32 Skyline=(Parcel%3u==0u?Block:Parcel)%9u;
        const FName Shape=Skyline<3u?Gate:Skyline<6u?Terrace:Skyline<8u?Diagonal:Spire;
        const bool Turn=((Block^(Parcel%7u==0u?8u:0u))&8u)!=0u;
        const FVector Scale(Turn?D/36.:Sx,Turn?W/44.:Sy,(Upper*ModuleHeight+2.6)/(Shape==Spire?39.7:28.));
        Batch.Add(Shape,Base+FVector(0.,0.,6.+(Floors-Upper)*ModuleHeight),Scale,Bearing*FRotator(0.,Turn?90.:0.,0.).Quaternion());
    }
    else
    {
        const double Top=Round?1.:((Floors-.5)/Floors>.81?.80:(Floors-.5)/Floors>.66?.92:1.);
        const double PlantHeight=Parcel%4u==0u?.45:Parcel%4u==1u?.78:1.;
        const bool Garden=!Round && Parcel%3u!=0u;
        Batch.Add(Garden?Court:Crown,Base+FVector(0.,0.,6.+Height),FVector(Sx*Top,Sy*Top,Garden?.84:PlantHeight),Bearing);
    }
}
}

bool CivilArchitecture::Enabled()
{
#if WITH_DEV_AUTOMATION_TESTS
    return !FParse::Param(FCommandLine::Get(),TEXT("OriginalArchitecture"));
#else
    return true;
#endif
}

UStaticMeshComponent* CivilArchitecture::Place(AActor& Owner,const TCHAR* Asset,FVector PositionM,FRotator Rotation)
{
    if(!Enabled()) return nullptr;
    auto* Part=SurveyArt::Attach(Owner,TEXT("Architecture"),Asset,PositionM*100.);
    if(Part)
    {
        Part->SetRelativeRotation(Rotation);
        Part->ComponentTags.Add(TEXT("CivilArchitecture"));
        UseAuthoredHull(*Part);
    }
    return Part;
}

void CivilArchitecture::TaskLight(AActor& Owner,FVector Metres,FVector Aim,float Lumens,float ReachM,float HalfAngle,FLinearColor Colour)
{
    if(!Enabled()) return;
    auto* Light=NewObject<USpotLightComponent>(&Owner);
    Light->SetupAttachment(Owner.GetRootComponent());Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocationAndRotation(Metres*100.,Aim.Rotation());
    Light->IntensityUnits=ELightUnits::Lumens;Light->SetIntensity(Lumens);
    Light->SetLightColor(Colour);Light->SetInnerConeAngle(HalfAngle*.64f);
    Light->SetOuterConeAngle(HalfAngle);Light->SetAttenuationRadius(ReachM*100.f);
    Light->SetSourceRadius(ReachM*1.9f);Light->SetCastShadows(false);
    Light->SetMaxDrawDistance(ReachM*1350.f);
    Owner.AddInstanceComponent(Light);Light->RegisterComponent();
}

void CivilArchitecture::DressPort(ASurveyPort& Port,TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& Layers,
    USceneComponent& Car,TFunctionRef<double(double,double)> Ground)
{
    if(!Enabled()) return;
    FArchitectureBatch Batch;
    if(!Batch.Load({Gallery,FinTower,Rotunda,Podium,Crown,Commons,Beacon,Terminal,Satellite,Hangar,Rail,Gate,Terrace,Diagonal,Avenue})) return;
    if(!Batch.Load({SortHall,Transfer,Court,Spire,Slip,TankHeader,Steps},true))return;
    if(!Batch.Load({AvenueCast,Curb,Relay,Shade,SlotDrain,Post,Turnaround,Wash},true))return;
    if(!Batch.Load({TEXT("OldDivide"),TEXT("DarkParting"),TEXT("BraidedFan")},true))return;
    if(!Batch.Load({TEXT("ValleyScarp"),TEXT("WashRidge"),TEXT("WindShelf"),TEXT("CrushedToe")},true))return;
    if(!Batch.Load({TEXT("SideLanding"),TEXT("PressureLoop"),TEXT("BasinManifold"),TEXT("LoopThroat")},true))return;
    if(!Batch.Load({CrossDock,RecoveryBay,StackCourt,QuarryTube,Bent,SampleLift,BendMarker,Feeder},true))return;
    if(!Batch.Load({PressureWorks,TransferWorks,TEXT("CoolingCourt"),TEXT("DryCooler"),TEXT("SenderBay")},true))return;
    if(!Batch.Load({TEXT("SurveyStand"),TEXT("FreightStand"),TEXT("LandingApron"),TEXT("SatelliteApron"),
                    TEXT("ApronGrate"),TEXT("ApronInterceptor"),TEXT("FreightStandOccluder"),
                    TEXT("SurveyStandOccluder"),TEXT("LandingApronOccluder")},true))return;
    if(!Batch.Load({TEXT("PortShoulder"),TEXT("AirsideGravel"),TEXT("ServiceLane"),TEXT("SignalVerge"),
                    TEXT("TerminalVestibule"),TEXT("CoreReceiver"),TEXT("HangarGuide"),TEXT("HangarLoadStep"),
                    TEXT("TowerLouvres"),TEXT("ShoreService")},true))return;

    if(!Batch.Load({TEXT("ConcourseSteps"),TEXT("StepOccluder"),TEXT("StepLanding"),TEXT("PlatformEdge"),
                    TEXT("GuideOccluder"),TEXT("SillOccluder"),TEXT("EdgeOccluder")},true))return;
    for(int32 Stop:{0,ASurveyPort::Spans})
    {
        const FVector Centre=ASurveyPort::RailPoint(Stop)-FVector(0.,0.,.55);
        Batch.Add(TEXT("ConcourseSteps"),Centre);
        Batch.Add(TEXT("StepLanding"),Centre);
        for(double Sign:{-1.,1.})
        {
            for(int32 Module=1;Module<=3;++Module)
                Batch.Add(TEXT("PlatformEdge"),Centre+FVector(6.*Module*Sign,0.,0.));
            // Five remaining metres of the original 52 m slab at either end.
            Batch.Add(TEXT("PlatformEdge"),Centre+FVector(23.50*Sign,0.,0.),FVector(5./6.,1.,1.));
        }
    }

    // The central stand is the working berth. Deliveries approach the west
    // roller bed from behind the wing. Keep the eastern crossing to the train free.
    const double Deck=Port.GetActorTransform().InverseTransformPosition(Port.PadPosition(0)).Z*.01;
    Batch.Add(TEXT("CoreReceiver"),FVector(-15.8,21.70,Deck));
    TaskLight(Port,FVector(-15.8,21.24,Deck+2.90),FVector(.04,.07,-1.),49.f,4.6f,57.f,FLinearColor(1.f,.424f,.127f));
    UCivilShiftCrew::Install(Port,ESurveyBody::Meridian,FVector(-15.8,20.861,Deck),90.,ECivilWork::Counter,17.52);
    UCivilShiftCrew::Install(Port,ESurveyBody::Meridian,FVector(-20.24,16.35,Deck),0.,ECivilWork::Barrow,11.39);
    Batch.Add(TEXT("ShoreService"),FVector(-29.41,-7.15,.21),FVector::OneVector,FRotator(0.,90.,0.).Quaternion());
    UCivilShiftCrew::Install(Port,ESurveyBody::Meridian,FVector(-28.407,-7.80,.21),180.,ECivilWork::Lamps,3.82);
    Batch.Add(TEXT("TowerLouvres"),FVector(-65.,78.,0.));
    for(const double Y:{-62.,62.})
    {
        Batch.Add(TEXT("TerminalVestibule"),FVector(30.9,Y,.21));
        for(double Offset:{-1.24,1.24})
            TaskLight(Port,FVector(29.162,Y+Offset,3.743),FVector(-.16,0.,-1.),68.f,6.15f,59.f,FLinearColor(1.f,.424f,.127f));
    }
    Batch.Add(TEXT("PortShoulder"),FVector::ZeroVector);
    Batch.Add(TEXT("ServiceLane"),FVector::ZeroVector);
    for(int32 I=0;I<20;++I)
    {
        const double Y=-84.8+I*8.67;
        Batch.Add(TEXT("AirsideGravel"),FVector(0.,Y,Ground(-46.,Y)),FVector(1.,.64+.17*(I%3),1.));
    }
    for(double Y:{-87.,-65.,-43.,-23.,3.,29.,55.,81.})
        Batch.Add(TEXT("SignalVerge"),FVector(-42.52,Y,.21));
    for(int32 I=0;I<8;++I)for(int Side:{-1,1})
    {
        const double X=7.5+4.64*Side,Y=-163.-16.61*I;
        Batch.Add(TEXT("SignalVerge"),FVector(X,Y,Ground(X,Y)));
    }
    int32 StandCount=0;
    UHierarchicalInstancedStaticMeshComponent* Terraces=nullptr;
    for(auto Layer:Layers)
    {
        const FName Name=Layer->GetFName();
        if(Name==TEXT("BlockDeck") && Layer->NumCustomDataFloats==6)Terraces=Layer.Get();
        const bool Glass=Name==TEXT("Glass"),Drum=Name==TEXT("Drum"),Shell=Name==TEXT("Shell"),Dome=Name==TEXT("Dome"),
            Concrete=Name==TEXT("Concrete"),Alloy=Name==TEXT("Alloy"),Mast=Name==TEXT("Mast"),Edge=Name==TEXT("IceLight"),Lamp=Name==TEXT("AmberLight");
        const bool Stripe=Name==TEXT("Paint"),Paved=Name==TEXT("Asphalt");
        if(!(Glass || Drum || Shell || Dome || Concrete || Alloy || Mast || Edge || Lamp || Stripe || Paved)) continue;
        int32 AddressIndex=0;
        auto Context=[&](int32 Index){
            if(Layer->NumCustomDataFloats!=3)return FVector3f(1.51f,.45f,.1f);
            const float* Data=&Layer->PerInstanceSMCustomData[Index*3];
            return FVector3f(Data[0],Data[1],Data[2]);
        };
        SurveyArt::ReplaceDressedInstances(*Layer,[&](const FTransform& T)
        {
            Batch.Address=Context(AddressIndex++);
            const FVector P=T.GetLocation()*.01,S=T.GetScale3D();
            const FVector Base=P-FVector(0.,0.,S.Z*.5);
            const double N=FMath::Abs(P.Y);
            // The collision layer retains all surveyed surfaces. Inlaid paint
            // shares the bearing course, and corner lenses sit inside the bezel.
            if(P.Y>1.50 && P.Y<5.41 && (FMath::Abs(P.X-ASurveyPort::AirportStation)<1.01 ||
                FMath::Abs(P.X-ASurveyPort::CityStation)<1.01))
            {
                if(Lamp && S.Equals(FVector(48.,.32,.07),.001))return true;
                if(Stripe && S.Equals(FVector(1.83,.045,.018),.001))return true;
                if(Alloy && (S.Equals(FVector(1.96,.265,.025),.001) || S.Equals(FVector(.048,.048,.87),.001) ||
                    S.Equals(FVector(1.82,FVector(0.,.56,.195).Size(),.04),.001) ||
                    S.Equals(FVector(FVector(0.,3.09,1.58).Size()+.08,.055,.055),.001)))return true;
            }
            if(Stripe)return FMath::IsNearlyEqual(S.Z,.04,.001);
            if(Edge && S.Equals(FVector(2.7,.55,.21),.001))return true;
            if(Paved)
            {
                const bool Light=S.Equals(FVector(54.,50.,.8),.002);
                if(!Light && !S.Equals(FVector(119.,77.,.8),.002))return false;
                const int32 Serial=Light?(N<1.?0:P.Y<0.?1:2):StandCount;
                Batch.Address=FVector3f(float(S.X),float(S.Y),float(Serial));
                Batch.Add(Light?TEXT("SurveyStand"):TEXT("FreightStand"),P+FVector(0.,0.,.4));
                ++StandCount;
                return true;
            }
            if(Concrete && S.Equals(FVector(86.,192.,1.21),.002))
            {
                const FVector Top=P+FVector(0.,0.,S.Z*.5);
                Batch.Address=FVector3f(86.f,192.f,-1.f);
                Batch.Add(TEXT("LandingApron"),Top);
                for(int32 I=-30;I<=30;++I)
                    Batch.Add((I+2)%9==0?TEXT("ApronInterceptor"):TEXT("ApronGrate"),Top+FVector(-41.366,I*3.,0.));
                return true;
            }
            if(Concrete && S.Equals(FVector(284.,202.,13.5),.002))
            {
                Batch.Address=FVector3f(284.f,202.f,-2.f);
                Batch.Add(TEXT("SatelliteApron"),P+FVector(0.,0.,S.Z*.5));
                return true;
            }
            // Leave the tower's original query shapes in the source layer.
            if((Drum || Mast || Shell) && FMath::Abs(P.X+65.)<.01 && FMath::Abs(P.Y-78.)<.01)
                return true;
            if(InCity(P))
            {
                if(Glass)
                {
                    // Adjacent bodies share a bearing. The upper steps one metre
                    // along the local frontage, independent of its azimuth.
                    return true;
                }
                if(Drum)
                {
                    if(FMath::IsNearlyEqual(S.X,142.)) Batch.Add(Commons,Base+FVector(0,0,1.),FVector::OneVector,T.GetRotation());
                    else if(FMath::Abs(P.X-ASurveyPort::CityStation)<.01 && FMath::Abs(P.Y-78.)<.01)
                    {
                        if(FMath::IsNearlyEqual(S.X,81.)) Batch.Add(Beacon,Base);
                    }
                    else AddBuilding(Batch,Base-FVector(0,0,4.),S.X,S.Y,S.Z/.73,true,T.GetRotation());
                    return true;
                }
                if(Shell) return !(FMath::IsNearlyEqual(S.X,20.) && FMath::IsNearlyEqual(S.Y,38.));
                if(Dome) return true;
                if(Concrete && (FMath::IsNearlyEqual(S.Z,6.) || FMath::IsNearlyEqual(S.Z,7.)) && S.X>22 && S.Y>22) return true;
                if(Mast && FMath::Abs(P.X-ASurveyPort::CityStation)<.1 && FMath::Abs(P.Y-78.)<.1) return true;
                if(Alloy && FMath::IsNearlyEqual(S.X,2.4,.002) && FMath::IsNearlyEqual(S.Y,3.2,.002)) return true;
            }
            if((Glass || Shell) && FMath::Abs(P.X-42.)<.01 && FMath::Abs(N-62.)<.01)
            {
                if(Glass) Batch.Add(Terminal,Base);
                return true;
            }
            if((Glass || Shell) && FMath::Abs(N-202.)<.01 && (FMath::Abs(P.X+145.)<.01 || FMath::Abs(P.X+462.)<.01))
            {
                if(Glass) for(int I=0;I<10;++I)
                    Batch.Add(Satellite,Base+FVector(-112.5+I*25.,0.,0.),FVector::OneVector,FRotator(0,90.,0).Quaternion());
                return true;
            }
            if(Concrete && FMath::IsNearlyEqual(N,384.) && FMath::IsNearlyEqual(S.X,130.))
            {
                const double Sign=FMath::Sign(P.Y);
                const FVector Origin(P.X,Sign*350.,Base.Z+2.);
                const FQuat Face=FRotator(0,Sign>0.?0.:180.,0).Quaternion();
                Batch.Add(Hangar,Origin,FVector::OneVector,Face);
                Batch.Add(TEXT("HangarGuide"),Origin+FVector(0.,0.,.13),FVector::OneVector,Face);
                if(Sign<0. && FMath::Abs(P.X+107.)<.01)
                {
                    Batch.Add(TEXT("HangarLoadStep"),FVector(-85.,-313.98,Origin.Z+.13));
                    TaskLight(Port,Origin+FVector(23.20,14.82,2.812),FVector(-.12,.04,-1.),179.f,6.85f,57.f,FLinearColor(1.f,.512f,.208f));
                }
                for(double X:{-43.,-15.,15.,43.})
                    TaskLight(Port,Origin+FVector(Sign*X,Sign*(-12.),26.6),FVector(0.,Sign*.27,-1.),11800.f,49.f,56.f,FLinearColor(1.f,.424f,.127f));
                SurveyArt::PlaceFieldEquipment(Port,TEXT("FieldTransit"),(Origin+FVector(Sign*(-26.),Sign*(-14.),.14))*100.,Sign*16.f,Origin.Z*100.+13.);
                SurveyArt::PlaceFieldEquipment(Port,TEXT("CoreTrolley"),(Origin+FVector(Sign*(-20.),Sign*(-15.),.14))*100.,Sign*(-48.f),Origin.Z*100.+13.);
                return true;
            }
            if(Shell && FMath::IsNearlyEqual(N,350.) && FMath::IsNearlyEqual(S.X,135.)) return true;
            if(Alloy && FMath::IsNearlyEqual(N,350.) && FMath::IsNearlyEqual(S.Y,70.)) return true;
            if(Lamp && FMath::IsNearlyEqual(N,315.) && FMath::IsNearlyEqual(S.X,119.)) return true;
            if(Alloy && FMath::IsNearlyEqual(S.Y,5.6,.002) && FMath::IsNearlyEqual(S.Z,2.3,.002)) return true;
            return Edge && FMath::IsNearlyEqual(S.Y,.19,.002) && FMath::IsNearlyEqual(S.Z,.14,.002);
        });
        if(Glass)
        {
            for(int32 I=0;I+1<Layer->GetInstanceCount();++I)
            {
                FTransform Lower,Upper;Layer->GetInstanceTransform(I,Lower);Layer->GetInstanceTransform(I+1,Upper);
                const FVector P=Lower.GetLocation()*.01,Q=Upper.GetLocation()*.01,Size=Lower.GetScale3D();
                const FQuat Bearing=Lower.GetRotation();
                if(InCity(P) && (Q-P-Bearing.GetAxisX()).Size2D()<.02 && Q.Z>P.Z &&
                    FMath::IsNearlyEqual(Upper.GetScale3D().Z,Size.Z*(.28/.72),.01))
                {
                    Batch.Address=Context(I);
                    AddBuilding(Batch,P-FVector(0.,0.,Size.Z*.5+5.),Size.X,Size.Y,Size.Z/.72,false,Bearing);
                    ++I;
                }
            }
        }
    }
    for(int32 I=0;I<ASurveyPort::Spans;++I)
    {
        const FVector A=ASurveyPort::RailPoint(I),B=ASurveyPort::RailPoint(I+1);
        const FVector Along=B-A;
        const int32 Sections=FMath::Max(1,FMath::RoundToInt(Along.Size()/25.));
        const FQuat Slope=FRotationMatrix::MakeFromXZ(Along,FVector::UpVector).ToQuat();
        for(int32 J=0;J<Sections;++J)
            Batch.Add(Rail,FMath::Lerp(A,B,(J+.5)/Sections),FVector(Along.Size()/(Sections*25.),1.,1.),Slope);
    }
    // The timetable stops the carriage centre on the station datum. Continue the
    // same guideway past it so that both bogies stay on rail at each terminus.
    for(const int32 End:{0,ASurveyPort::Spans})
    {
        const FVector Stop=ASurveyPort::RailPoint(End);
        const FVector Inward=ASurveyPort::RailPoint(End==0?1:End-1)-Stop;
        const FVector Outward=-Inward.GetSafeNormal();
        Batch.Add(Rail,Stop+Outward*12.5,FVector::OneVector,
            FRotationMatrix::MakeFromXZ(End==0?-Outward:Outward,FVector::UpVector).ToQuat());
    }
    // Sidewalks and utility lanes follow local grade. The central exchange, its
    // accessible interchange and the right of way for the express remain open.
    for(int I=-135;I<=135;++I)
    {
        if(FMath::Abs(I)<=3) continue;
        const double X=ASurveyPort::CityStation+I*32.;
        for(double Side:{-1.,1.})
        {
            const double Y=Side*46.;
            const FVector East(1.,0.,(Ground(X+8.,Y)-Ground(X-8.,Y))/16.);
            const FVector North(0.,1.,(Ground(X,Y+6.)-Ground(X,Y-6.))/12.);
            const FQuat Grade=FRotationMatrix::MakeFromXY(East*Side,North*Side).ToQuat();
            const FVector Base(X,Y,Ground(X,Y)+.035);
            Batch.Add(Avenue,Base,FVector::OneVector,Grade);
            auto OnSlab=[&](FVector Offset){return Base+Grade.RotateVector(Offset);};
            Batch.Add(Relay,OnSlab({7.75,-8.8,.07}),FVector::OneVector,Grade);
            for(double Inlet:{-12.,-4.,4.,12.})
                Batch.Add(SlotDrain,OnSlab({Inlet,-6.5,.087}),FVector::OneVector,Grade);
            // Banks of short shelters mark the ends of the public transfer
            // walks. The light standard and the relay case are the supports.
            const int ShortSide=Side>0.?I:-I;
            if((ShortSide>=-15 && ShortSide<=-13) || ShortSide==-11 || ShortSide==-9 ||
                ShortSide==6 || ShortSide==7 || ShortSide==11 ||
                (FMath::Abs(I)>18 && FMath::Abs(ShortSide+2)%23<3))
                Batch.Add(Shade,OnSlab({0.,0.,.07}),FVector::OneVector,Grade);
            if((Side>0. && (I==-13 || I==-11 || I==9)) || (Side<0. && I==6))
                UCivilShiftCrew::Install(Port,ESurveyBody::Meridian,OnSlab({-.5,-3.9,.15}),
                    Side>0.?0.:180.,ECivilWork::Barrow,1.17*I+20.);
        }
    }
    // Surviving machine shops between the old 93 m boulevard and the new
    // 123 m loading lane. Leave cross streets and the exchange axis open.
    struct FShop { double East,Sign; FName Kind; };
    const FShop Arcade[]={
        {-139.,1.,Post},{-152.75,1.,Turnaround},{-167.15,1.,Wash},
        {-216.,1.,Wash},{-231.,1.,Turnaround},{-371.,1.,Turnaround},
        {-385.25,1.,Wash},{-401.25,1.,Post},{-528.,1.,Post},{-541.2,1.,Turnaround},
        {161.,1.,Turnaround},{174.8,1.,Post},{191.2,1.,Wash},
        {336.,1.,Wash},{351.,1.,Turnaround},{675.,1.,Turnaround},{689.85,1.,Wash},
        {-167.,-1.,Wash},{-181.2,-1.,Turnaround},{-374.4,-1.,Turnaround},
        {-388.7,-1.,Wash},{-481.,-1.,Post},{-495.6,-1.,Turnaround},
        {121.,-1.,Post},{135.2,-1.,Turnaround},{150.5,-1.,Wash},{210.,-1.,Wash}};
    // These small close lights sit under a deep overhang, sharing the
    // daylight white point of the port. Match their pools to the lens.
    FLinearColor CounterColour(1.f,.424f,.127f);
    float CounterLevel=52.f;
#if WITH_DEV_AUTOMATION_TESTS
    if(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("FieldShopWhite")))
            CounterColour=FLinearColor(1.f,.91f,.79f);
        FParse::Value(FCommandLine::Get(),TEXT("FieldShopLumens="),CounterLevel);
    }
#endif
    for(const auto& Shop:Arcade)
    {
        const double X=ASurveyPort::CityStation+Shop.East,Y=111.*Shop.Sign;
        const FQuat Facing=FRotator(0.,Y>0.?0.:180.,0.).Quaternion();
        const double Width=Shop.Kind==Wash?16.3:Shop.Kind==Turnaround?11.25:14.3;
        const FVector East(1.,0.,(Ground(X+5.,Y)-Ground(X-5.,Y))*.1);
        const FVector North(0.,1.,(Ground(X,Y+6.)-Ground(X,Y-6.))/12.);
        const FQuat Grade=FRotationMatrix::MakeFromXY(East*Shop.Sign,North*Shop.Sign).ToQuat();
        Batch.Add(Curb,FVector(X,Y,Ground(X,Y)),FVector(Width,1.,1.),Grade);
        Batch.Add(Shop.Kind,FVector(X,Y,Ground(X,Y)+.012),FVector::OneVector,Facing);
        if(Shop.Kind==Turnaround || Shop.Kind==Post)
        {
            const bool Shopfront=Shop.Kind==Turnaround;
            const FVector Lamp=Facing.RotateVector(Shopfront?FVector(.333,-3.68,3.61):FVector(4.77,-2.42,3.89));
            TaskLight(Port,FVector(X,Y,Ground(X,Y))+Lamp,FVector(0.,.13*Shop.Sign,-1.),
                Shopfront?CounterLevel:CounterLevel*(510.f/415.f),4.56f,57.f,CounterColour);
        }
    }
    CivilArchitecture::BuildConnections(Port,Ground,[&](FName Asset,FVector Position,FVector Scale,FQuat Rotation)
    {
        Batch.Add(Asset,Position,Scale,Rotation);
    });
    if(Terraces)Batch.DressYards(*Terraces);
    Batch.Project(Avenue,AvenueCast);
    Batch.Project(TEXT("SurveyStand"),TEXT("SurveyStandOccluder"));
    Batch.Project(TEXT("FreightStand"),TEXT("FreightStandOccluder"));
    Batch.Project(TEXT("LandingApron"),TEXT("LandingApronOccluder"));
    Batch.Project(Rail,TEXT("GuideOccluder"));
    Batch.Project(TEXT("ConcourseSteps"),TEXT("StepOccluder"));
    Batch.Project(TEXT("StepLanding"),TEXT("SillOccluder"));
    Batch.Project(TEXT("PlatformEdge"),TEXT("EdgeOccluder"));
    Batch.Install(Port);
    if(auto* Interior=Place(Port,TEXT("CarriageFittings"),FVector::ZeroVector))
    {
        Interior->SetMobility(EComponentMobility::Movable);
        Interior->AttachToComponent(&Car,FAttachmentTransformRules::KeepRelativeTransform);
        FieldworkDepth::Companion(Interior,TEXT("RackOccluder"));
    }
}

bool CivilArchitecture::DressServiceStreet(AActor& District,const TCHAR* Model,bool Iron,bool Ice,TFunctionRef<double(double,double)> Ground)
{
    if(!Enabled()) return false;
    const FName Name(Model);
    const FName Utility(Iron?TEXT("RedbankCompressor"):Ice?TEXT("ColdstepReservoir"):TEXT("AshgateScrubber"));
    FArchitectureBatch Batch;
    if(!Batch.Load({Name,Utility})) return false;
    for(int Row=0;Row<3;++Row)
        for(int Bay=0;Bay<7;++Bay)
        {
            const double X=-57.+26.*Bay,Y=Row==0?-37.:Row==1?-66.:71.;
            const double W=10.+2.*((Bay+2*Row)%4),D=10.+3.*((2*Bay+Row)%3);
            const double H=(Iron?9.:Ice?5.:7.)+((Bay+3*Row)%5)*(Ice?.75:1.25);
            const bool CornerPlant=(Bay+2*Row)%3==1;
            const double Eave=CornerPlant?(Iron?9.76:Ice?6.68:9.82):(Iron?9.62:Ice?6.03:8.63);
            const double Z=Ground(X,Y),Sign=Row==2?1.:-1.;
            Batch.Add(CornerPlant?Utility:Name,FVector(X,Y,Z),FVector(W/12.,D/13.,H/Eave),
                FRotator(0.,Row==2?0.:180.,0.).Quaternion());
            if(CornerPlant && (Iron || Ice))
            {
                auto AddFixture=[&](double LampX,double LampY,double LampZ,float Lumens,float Range)
                {
                    TaskLight(District,FVector(X+Sign*LampX*W/12.,Y+Sign*LampY*D/13.,Z+LampZ*H/Eave),
                        FVector(0.,-Sign*.34,-1.),Lumens,Range,67.f);
                };
                if(Ice) AddFixture(-1.70,-8.18,3.39,225.f,6.f);
                else for(double LampX:{-3.20,0.,3.20}) AddFixture(LampX,-6.88,3.72,245.f,8.f);
            }
        }
    Batch.Install(District,190000);
    return true;
}

bool CivilArchitecture::IsServiceEnvelope(FVector P)
{
    if(P.X< -64. || P.X>107.) return false;
    for(double Y:{-37.,-66.,71.})
        if(FMath::Abs(Y-P.Y)<8.01) return true;
    return false;
}
