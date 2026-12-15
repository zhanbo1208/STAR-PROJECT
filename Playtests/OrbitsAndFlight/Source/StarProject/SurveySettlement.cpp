#include "SurveySettlement.h"
#include "SurveyArt.h"
#include "FieldworkDepth.h"
#include "CivilArchitecture.h"
#include "QuarryBasaltOutcrop.h"
#include "SurveyPort.h"
#include "SurveyTerrain.h"
#include "SurveyAtmosphereModel.h"
#include "ProceduralMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace MeridianSites
{
enum EPart { Stone, Shell, Bronze, Glass, Steel, Pipe, Luminaire, Marking, Core, CoreBand, Label, Count };
struct FFinish { const TCHAR* Name; const TCHAR* Material; int CullDistance; };
const FFinish Finishes[] = {
    {TEXT("Masonry"), TEXT("Concrete"), 180000}, {TEXT("Roof"), TEXT("Shell"), 180000},
    {TEXT("Copper"), TEXT("Bronze"), 65000}, {TEXT("Glazing"), TEXT("Glass"), 95000},
    {TEXT("Frame"), TEXT("Alloy"), 150000}, {TEXT("Vessels"), TEXT("Alloy"), 150000},
    {TEXT("Lighting"), TEXT("IceLight"), 32000}, {TEXT("Wayfinding"), TEXT("AmberLight"), 32000},
    {TEXT("DrillCore"), TEXT("Concrete"), 4500}, {TEXT("CoreBand"), TEXT("Bronze"), 4500},
    {TEXT("TrayLabel"), TEXT("Paint"), 4500}
};

FVector SurfaceAt(const FVector& P)
{
    return P.GetSafeNormal() * SurveyTerrain::GroundRadius(P);
}

// Local centimetres. The dial faces the visitor on the south side of the counter.
const FVector DialCenter(139., 169., 137.);
double DialAngle(double PressurePa)
{
    return 225. - 270. * FMath::Clamp(PressurePa / 100000., 0., 1.);
}
}

ASurveySettlement::ASurveySettlement()
{
    using namespace MeridianSites;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SiteOrigin")));
    RootComponent->SetMobility(EComponentMobility::Static);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    for (int I = 0; I < Count; ++I)
    {
        const auto& Finish = Finishes[I];
        auto* Layer = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Finish.Name);
        Layer->SetupAttachment(RootComponent);
        Layer->SetStaticMesh(I == Pipe || I == Core || I == CoreBand ? Cylinder.Object : Cube.Object);
        const FString Path = FString::Printf(TEXT("/Game/Survey/Port/M_%s"), Finish.Material);
        ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(*Path);
        Layer->SetMaterial(0, Material.Object);
        Layer->SetMobility(EComponentMobility::Static);
        Layer->SetCollisionProfileName(TEXT("BlockAll"));
        Layer->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
        if (I == Luminaire || I == Marking || I == Core || I == CoreBand || I == Label)
            Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Layer->SetCullDistances(Finish.CullDistance * 3 / 4, Finish.CullDistance);
        Layer->SetCanEverAffectNavigation(false);
        SiteMeshes.Add(Layer);
    }
    Specimen = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("VentifactSpecimen"));
    Specimen->SetupAttachment(RootComponent);
    Specimen->SetRelativeLocation(FVector(-85., 190., 120.));
    Specimen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Specimen->SetCanEverAffectNavigation(false);
    Specimen->SetCullDistance(3500.f);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basalt(TEXT("/Game/Survey/Geology/Scans/MI_BasaltBlock"));
    if (Basalt.Succeeded()) Specimen->SetMaterial(0, Basalt.Object);
    GaugeNeedle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LockerGaugeNeedle"));
    GaugeNeedle->SetupAttachment(RootComponent);
    GaugeNeedle->SetMobility(EComponentMobility::Movable);
    GaugeNeedle->SetStaticMesh(Cube.Object);
    GaugeNeedle->SetMaterial(0, SiteMeshes[Marking]->GetMaterial(0));
    GaugeNeedle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GaugeNeedle->SetCanEverAffectNavigation(false);
    GaugeNeedle->SetCastShadow(false);
    GaugeNeedle->SetCullDistance(3200.f);
    Fascia = CreateDefaultSubobject<UTextRenderComponent>(TEXT("EntranceSign"));
    Fascia->SetupAttachment(RootComponent);
    Fascia->SetHorizontalAlignment(EHTA_Center);
    Fascia->SetVerticalAlignment(EVRTA_TextCenter);
    Fascia->SetTextRenderColor(FColor(219, 248, 245));
    Fascia->SetWorldSize(34.f);
    Fascia->SetCullDistance(14000.f);
    Fascia->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    auto* BenchLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("SampleBenchLight"));
    BenchLight->SetupAttachment(RootComponent);
    BenchLight->SetRelativeLocationAndRotation(FVector(0., 190., 431.), FRotator(-90., 0., 0.));
    BenchLight->SetMobility(EComponentMobility::Movable);
    BenchLight->SetIntensityUnits(ELightUnits::Lumens);
    BenchLight->SetIntensity(195.f);
    BenchLight->SetSourceRadius(25.f);
    BenchLight->SetSpecularScale(.56f);
    BenchLight->SetLightColor(FLinearColor(1.f, .62f, .32f));
    BenchLight->SetInnerConeAngle(24.f);
    BenchLight->SetOuterConeAngle(52.f);
    BenchLight->SetAttenuationRadius(750.f);
    BenchLight->SetCastShadows(false);
    BenchLight->SetMaxDrawDistance(7000.f);
    BenchLight->MaxDistanceFadeRange = 2000.f;
}

void ASurveySettlement::InstallSites(UWorld* World, const FTransform& PortFrame)
{
    using MeridianSites::SurfaceAt;
    bool Present[2] = {};
    for (TActorIterator<ASurveySettlement> Site(World); Site; ++Site) Present[Site->bQuarry] = true;
    for (int I = 0; I < 2; ++I)
    {
        if (Present[I]) continue;
        const FVector SiteMetres = I == 0 ? FVector(ASurveyPort::CityStation + 38., 25., 0.)
                                         : FVector(MeridianLayout::QuarryEastM, MeridianLayout::QuarryNorthM, 0.);
        const FVector Seed = PortFrame.TransformPosition(SiteMetres * 100.);
        const FVector Center = SurfaceAt(Seed);
        const FVector East = PortFrame.GetUnitAxis(EAxis::X), North = PortFrame.GetUnitAxis(EAxis::Y);
        const FVector Along = SurfaceAt(Center + East * 100.) - SurfaceAt(Center - East * 100.);
        const FVector Across = SurfaceAt(Center + North * 100.) - SurfaceAt(Center - North * 100.);
        const FTransform Frame(FRotationMatrix::MakeFromXY(Along, Across).ToQuat(), Center);
        auto* Site = World->SpawnActorDeferred<ASurveySettlement>(StaticClass(), Frame, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (Site)
        {
            Site->bQuarry = I != 0;
            Site->FinishSpawning(Frame);
        }
    }
}

double ASurveySettlement::Grade(double E, double N) const
{
    const FVector Projected = GetActorTransform().TransformPosition(FVector(E, N, 0.) * 100.);
    return GetActorTransform().InverseTransformPosition(MeridianSites::SurfaceAt(Projected)).Z * .01;
}

FVector ASurveySettlement::StandingPoint(double E, double N, double Height) const
{
    return GetActorTransform().TransformPosition(FVector(E, N, Grade(E, N) + Height) * 100.);
}

FVector ASurveySettlement::ServicePoint() const
{
    // In the clear aisle on the visitor side of each sample counter.
    return GetActorTransform().TransformPosition(FVector(0., 0., 185.));
}

void ASurveySettlement::BeginPlay()
{
    Super::BeginPlay();
    if(!bQuarry)
    {
        using namespace MeridianSites;
        auto Material=[](const TCHAR* Key)
        {
            return LoadObject<UMaterialInterface>(nullptr,*(FString(TEXT("/Game/Survey/Fieldwork/M_"))+Key));
        };
        auto Bind=[&](UStaticMeshComponent* Part,const TCHAR* Slot,const TCHAR* Key)
        {
            if(!Part)return;
            const int32 I=Part->GetMaterialIndex(FName(Slot));
            if(I!=INDEX_NONE)if(auto* Finish=Material(Key))Part->SetMaterial(I,Finish);
        };
        SurveyArt::Attach(*this,TEXT("SettlementArt"),TEXT("ExchangeArcade"));
        auto* Optical=CivilArchitecture::Place(*this,TEXT("ExchangeOpticalBench"),FVector(5.6,3.22,.1));
        Bind(Optical,TEXT("WarmLamp"),TEXT("WarmOpal"));
        Bind(Optical,TEXT("Stainless"),TEXT("LockerSteel"));
        Bind(Optical,TEXT("Brass"),TEXT("SatinBrass"));
        Bind(Optical,TEXT("Frost"),TEXT("GlazeCream"));
        Bind(Optical,TEXT("Cladding"),TEXT("Petrol"));
        FieldworkDepth::Companion(Optical,TEXT("OpticalOccluder"));
        if(Optical)
        {
            const int32 Glazed=Optical->GetMaterialIndex(TEXT("Glazed"));
            if(Glazed!=INDEX_NONE)
                if(auto* Pane=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Survey/SettlementArt/Finishes/MI_EnclosurePane")))
                    Optical->SetMaterial(Glazed,Pane);
        }

        // Retain the surveyed blocking shapes, dial index, sample and pressure
        // readout. Re-skin only the visible faces in front of those queries.
        if(auto* Finish=Material(TEXT("LockerSteel")))SiteMeshes[Steel]->SetMaterial(0,Finish);
        if(auto* Finish=Material(TEXT("SatinBrass")))
        {
            SiteMeshes[Bronze]->SetMaterial(0,Finish);
            SiteMeshes[CoreBand]->SetMaterial(0,Finish);
        }
        if(auto* Finish=Material(TEXT("GlazeCream")))SiteMeshes[MeridianSites::Label]->SetMaterial(0,Finish);
        for(int32 Layer:{int(Steel),int(Bronze),int(Glass),int(Stone),int(Luminaire),int(Pipe),int(Marking)})
            SurveyArt::ReplaceDressedInstances(*SiteMeshes[Layer],[Layer](const FTransform& T)
            {
                const FVector P=T.GetLocation()*.01,S=T.GetScale3D();
                if(Layer==Steel)return S.Equals(FVector(3.4,.8,.82),.001) || S.Equals(FVector(.10,.10,.32),.001);
                if(Layer==Bronze)return S.Equals(FVector(3.7,1.03,.13),.001);
                if(Layer==Glass)return S.Equals(FVector(.83,.15,.46),.001);
                if(Layer==Stone)return S.Equals(FVector(.61,.38,.15),.001);
                if(Layer==Luminaire)return FMath::Abs(P.Y-1.90)<.01 || FMath::Abs(P.Y-1.95)<.01 ||
                    FMath::Abs(P.Y-2.962)<.01;
                if(Layer==Pipe)return FMath::Abs(P.X-1.39)<.01 || FMath::Abs(P.X+2.35)<.01;
                return Layer==Marking && FMath::Abs(P.X+2.35)<.01;
            });
        for(const TCHAR* Key:{TEXT("AssayCabinet"),TEXT("CounterReader"),TEXT("WeighStation"),
            TEXT("ReferenceLocker"),TEXT("PressureInstrument"),TEXT("SectionSamples"),TEXT("BalanceLight"),TEXT("AssayLining"),TEXT("AccessionCases")})
        {
            if(auto* Part=SurveyArt::Attach(*this,TEXT("Fieldwork"),Key))
            {
                Part->SetCullDistance(24400.f);
                FieldworkDepth::Companion(Part,*(FString(Key)+TEXT("Occluder")));
            }
        }
        // The old cabinet extends into the accession table and through its rear
        // wall. Fit the visible drawer run to the 1.85 m opening on this side.
        auto* Query=SurveyArt::PlaceSiteDetail(*this,TEXT("SpecimenCabinet"),FVector(-375.,300.,15.),90.f);
        auto* Drawers=SurveyArt::Attach(*this,TEXT("WorldKits"),TEXT("SpecimenCabinet"),
            FVector(-375.,172.5,5.),FVector(.417,1.,1.),90.f);
        if(Query && Drawers)
        {
            Query->SetVisibility(false);
            Query->SetCastShadow(false);
            Bind(Drawers,TEXT("WarmLamp"),TEXT("WarmOpal"));
            Bind(Drawers,TEXT("Graphite"),TEXT("Petrol"));
            Bind(Drawers,TEXT("Offwhite"),TEXT("GlazeCream"));
            Bind(Drawers,TEXT("Stainless"),TEXT("LockerSteel"));
        }
        // Measured lowest fingertips (788.61, 1988.38, 1143.89) and
        // (1091.41, 1988.40, 1143.89) mm land on the silicone edge.
        SurveyArt::Attach(*this,TEXT("SettlementArt"),TEXT("SurveyDeskClerk"),
            FVector(-64.9,267.4,20.),FVector::OneVector,90.f);
        SurveyArt::Attach(*this,TEXT("Workshop"),TEXT("BenchVice"),FVector(-405.7,290.5,102.5));
        SurveyArt::Attach(*this,TEXT("Workshop"),TEXT("Hammer"),FVector(-462.,295.7,102.3),FVector::OneVector,-27.f);
        SurveyArt::Attach(*this,TEXT("Workshop"),TEXT("Spanner"),FVector(-492.,295.8,102.3),FVector::OneVector,-31.f);

        // Light the receiving tray and the face from the suspended fixture.
        // Keep the illumination local at the fixed 2810 K exterior balance.
        const FLinearColor Opal(1.f,.432f,.127f),Warm(1.f,.374f,.096f);
        if(auto* Key=Cast<USpotLightComponent>(GetDefaultSubobjectByName(TEXT("SampleBenchLight"))))
        {
            Key->SetRelativeLocationAndRotation(FVector(0.,142.5,268.5),FVector(-.096,.99,-1.).Rotation());
            Key->SetLightColor(Opal);
            Key->SetIntensity(36.f);
            Key->SetSourceRadius(12.f);
            Key->SetSpecularScale(.55f);
            Key->SetInnerConeAngle(16.f);
            Key->SetOuterConeAngle(46.f);
            Key->SetAttenuationRadius(268.f);
        }
        for(double S:{-1.,1.})
        {
            CivilArchitecture::TaskLight(*this,FVector(S*1.195,1.425,2.686),FVector(-S*.18,.275,-1.),
                49.f,2.975f,47.f,Opal);
            CivilArchitecture::TaskLight(*this,FVector(S*.972,-2.418,4.167),FVector(0.,.11,-1.),
                81.f,5.45f,54.f,Warm);
        }
        for(double X:{3.74,7.46})
            CivilArchitecture::TaskLight(*this,FVector(X,3.48,2.447),FVector(.0,-.215,-1.),27.f,2.53f,51.f,Opal);
        for(double X:{-6.95,-5.60,-4.25})
            CivilArchitecture::TaskLight(*this,FVector(X,2.942,2.873),FVector(.0,.326,-1.),24.f,2.715f,47.f,Opal);
        CivilArchitecture::TaskLight(*this,FVector(-3.439,1.725,1.852),FVector(.2,.0,-1.),11.f,1.86f,49.f,Opal);
    }
    if (bQuarry)
    {
        bool Silos=true;
        for(double X:{8.9,13.1})
            Silos &= CivilArchitecture::Place(*this,TEXT("QuarryBatchSilo"),FVector(X,9.,Grade(X,9.)))!=nullptr;
        if(Silos)
            for(int Layer:{int(MeridianSites::Stone),int(MeridianSites::Pipe)})
                SurveyArt::ReplaceDressedInstances(*SiteMeshes[Layer],[](const FTransform& T){
                    const FVector P=T.GetLocation()*.01;
                    return FMath::Abs(P.Y-9.)<.01 && (FMath::Abs(P.X-8.9)<.01 || FMath::Abs(P.X-13.1)<.01);
                });
        SurveyArt::PlaceFieldEquipment(*this,TEXT("FieldTransit"),FVector(5.7,-9.4,Grade(5.7,-9.4))*100.,32.f);
        SurveyArt::PlaceFieldEquipment(*this,TEXT("CoreTrolley"),FVector(-3.9,-7.1,Grade(-3.9,-7.1))*100.,-19.f);
        const FVector P = StandingPoint(8., -7.5, -.04);
        SurveyArt::PlaceSiteDetail(*this,TEXT("BasaltColonnade"),FVector(21.,-4.5,Grade(21.,-4.5))*100.);
        GetWorld()->SpawnActor<AQuarryBasaltOutcrop>(AQuarryBasaltOutcrop::StaticClass(), P, GetActorRotation());
    }
}

double ASurveySettlement::LockerPressure() const
{
    return SurveyAtmosphere::LockerPressurePa(InitialPressurePa, ReservoirPa,
        GetWorld()->GetTimeSeconds() - ValveChangedAt, bVenting);
}

void ASurveySettlement::SwitchLockerValve()
{
    InitialPressurePa = LockerPressure();
    ValveChangedAt = GetWorld()->GetTimeSeconds();
    bVenting = !bVenting;
    const FVector Vessel = GetActorTransform().TransformPosition(FVector(-235., 305., 100.));
    ReservoirPa = bVenting ? SurveyAtmosphere::Sample(SurveyAtmosphere::GetPlanet(0),
        (Vessel.Size() - SurveyTerrain::MeanRadius) * .01, FMath::Asin(Vessel.GetSafeNormal().Z)).PressurePa
        : SurveyAtmosphere::LockerSetpointPa;
    GetWorldTimerManager().SetTimer(GaugeTimer, this, &ASurveySettlement::UpdateGauge, .125f, true);
}

void ASurveySettlement::UpdateGauge()
{
    const double Pressure = HasActorBegunPlay() ? LockerPressure() : InitialPressurePa;
    const FRotator Rotation(MeridianSites::DialAngle(Pressure), 0., 0.);
    GaugeNeedle->SetRelativeTransform(FTransform(Rotation, MeridianSites::DialCenter +
        FVector(0., -1.6, 0.) + Rotation.Vector() * 7.2, FVector(.144, .009, .014)));
    if (HasActorBegunPlay() && FMath::Abs(Pressure - ReservoirPa) < 10.)
        GetWorldTimerManager().ClearTimer(GaugeTimer);
}

void ASurveySettlement::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    SurveyGeologyMesh::LoadSection(*Specimen, TEXT("MeridianVentifact.obj"), false);
    UpdateGauge();
    using namespace MeridianSites;
    TArray<FTransform> Parts[Count];
    // Metres, referenced to each site's surveyed tangent plane. Meshes are one metre.
    auto Box = [&](EPart Part, double X, double Y, double Base, double W, double D, double H)
    {
        Parts[Part].Emplace(FQuat::Identity, FVector(X, Y, Base + H * .5) * 100., FVector(W, D, H));
    };
    auto Girder = [&](FVector A, FVector B, double Section)
    {
        Parts[Steel].Emplace((B-A).Rotation(), (A+B) * 50., FVector((B-A).Size(), Section, Section));
    };
    // A covered public interior. The south side opens directly onto the station approach.
    const double HalfWidth = bQuarry ? 5. : 10.;
    Box(Stone, 0., .4, -.35, HalfWidth*2., 8., .45);
    Box(Stone, 0., 4.35, -.12, HalfWidth*2., .36, 3.25);
    Box(Glass, 0., 4.35, 3.13, HalfWidth*2., .24, 1.35);
    Box(Shell, 0., .5, 4.48, HalfWidth*2.+1.2, 9.6, .28);
    for (double X : {-HalfWidth+.2, 0., HalfWidth-.2})
    {
        Box(Steel, X, -3.4, .10, .22, .22, 4.38);
        Box(Steel, X, 4.20, .10, .22, .22, 4.38);
        Box(Bronze, X, .5, 4.22, .18, 8.9, .26);
    }
    Box(Steel, 0., -4.17, 3.85, HalfWidth*2.+1.2, .26, .65);
    Box(Luminaire, 0., -4.32, 3.89, HalfWidth*2.-.6, .03, .045);
    Fascia->SetRelativeLocationAndRotation(FVector(0.,-432.,421.), FRotator(0.,-90.,0.));
    Fascia->SetText(FText::FromString(bQuarry ? TEXT("CORE YARD   /   04") : TEXT("MERIDIAN   /   GEOLOGICAL EXCHANGE")));
    // The counter has a recessed toe-kick, a reader, sample trays and illuminated display.
    Box(Steel, 0., 2., .1, 3.4, .8, .82);
    Box(Bronze, 0., 1.94, .92, 3.7, 1.03, .13);
    Box(Glass, .65, 2.04, 1.05, .83, .15, .46);
    Box(Luminaire, 0., 1.90, 4.32, 1.25, .14, .06);
    Box(Luminaire, .65, 1.95, 1.16, .62, .025, .24);
    Box(Stone, -.85, 1.90, 1.05, .61, .38, .15);
    Box(Label, -.85, 1.703, 1.09, .26, .012, .065);
    Box(Steel, 1.39, 1.76, 1.05, .10, .10, .32);
    // Analog pressure dial, 0 to 100 kPa in 10 kPa divisions.
    Parts[Pipe].Emplace(FRotator(0., 0., 90.), DialCenter + FVector(0., 3., 0.), FVector(.41, .41, .06));
    for (int Tick = 0; Tick <= 10; ++Tick)
    {
        const FRotator Rotation(DialAngle(Tick * 10000.), 0., 0.);
        Parts[Label].Emplace(Rotation, DialCenter + FVector(0., -.5, 0.) + Rotation.Vector() * 16.8,
            FVector(Tick % 5 == 0 ? .048 : .030, .008, .009));
    }
    // A sealed reference-sample vessel sits behind the counter; the arcade is open to ambient air.
    Box(Pipe, -2.35, 3.05, .10, .95, .95, 1.45);
    Box(Pipe, -2.35, 3.05, 1.55, 1.02, 1.02, .09);
    Box(Marking, -2.35, 2.57, 1.16, .19, .07, .10);
    if (!bQuarry)
    {
        // Three accession bays, read from the open gallery. Successive shelf edges
        // carry one to three index marks above the sorting and inspection bench.
        constexpr double RackX = -5.6;
        Box(Steel, RackX, 3.82, .10, 4.25, .17, 2.83);
        Box(Bronze, RackX, 3.29, .87, 4.42, 1.22, .13);
        for (double X : {RackX-2.04, RackX+2.04})
            Box(Steel, X, 3.35, .10, .10, .81, 2.85);
        const FQuat HorizontalCore = FRotator(90., 0., 0.).Quaternion();
        for (int Shelf=0; Shelf<3; ++Shelf)
        {
            const double Z = 1.27 + .49*Shelf;
            Box(Steel, RackX, 3.49, Z, 4.16, .76, .065);
            for (int Bay=0; Bay<3; ++Bay)
            {
                const double X = RackX + (Bay-1)*1.35;
                Box(Label, X, 3.097, Z-.022, .40, .025, .11);
                for (int Bar=0; Bar<=Bay; ++Bar)
                    Box(Marking, X-.12+.085*Bar, 3.079, Z, .030, .016, .060);
                for (int Row=0; Row<2; ++Row)
                {
                    const double Length = .69+.095*((Shelf+2*Bay+Row)%5);
                    const double Y = 3.31+.27*Row, H = Z+.156;
                    Parts[Core].Emplace(HorizontalCore, FVector(X, Y, H)*100., FVector(.18,.18,Length));
                    Parts[CoreBand].Emplace(HorizontalCore, FVector(X+.5*Length-.077,Y,H)*100.,
                        FVector(.186,.186,.046));
                }
            }
        }
        Box(Shell, RackX, 3.42, 2.94, 4.34, .95, .103);
        Box(Luminaire, RackX, 2.962, 2.92, 4.09, .075, .035);
        // Street benches, divided glazing, bronze sun-breakers and a clerestory lantern.
        for (int Sign : {-1, 1})
        {
            const double X = Sign*7.05;
            Box(Stone, X, 1.60, .10, 3.25, .55, .37);
            Box(Bronze, X, 1.60, .47, 3.5, .73, .09);
            Box(Glass, Sign*9.85, 1.4, .20, .21, 5.55, 3.93);
            for (int Slat=0; Slat<8; ++Slat)
                Box(Bronze, Sign*10.08, -1.35+.75*Slat, .22, .32, .09, 3.87);
        }
        Box(Glass, 0., 2.5, 4.76, 13., 3.5, 1.1);
        Box(Shell, 0., 2.5, 5.86, 13.6, 4.05, .19);
        for (int I=-3; I<=3; ++I) Box(Steel, I*1.85, .73, 4.76, .13, .15, 1.1);
        for (int I=-2; I<=2; ++I)
        {
            const double X = 4.25*I;
            Box(Bronze, X, -7.3, Grade(X,-7.3)-.05, .20, .20, .83);
            Box(Luminaire, X, -7.3, Grade(X,-7.3)+.78, .18, .18, .12);
        }
    }
    else
    {
        // Drill headframe with open bracing, receiver silos and a sloping covered feed.
        constexpr double HeadX = -17., HeadY = 10.;
        const double Base = Grade(HeadX, HeadY);
        for (int S : {-1, 1})
        {
            for (int T : {-1, 1})
            {
                const FVector Foot(HeadX+2.6*S, HeadY+2.6*T, Base-.35);
                const FVector Crown(HeadX+1.25*S, HeadY+1.25*T, Base+11.8);
                Girder(Foot, Crown, .28);
                Girder(Foot, FVector(HeadX-1.9*S,HeadY+2.0*T,Base+6.1), .15);
            }
            const double SX = 11.+S*2.1, SY = 9., SZ = Grade(SX,SY);
            Box(Stone, SX, SY, SZ-.5, 3.8, 3.8, .88);
            Box(Pipe, SX, SY, SZ+.38, 3.5, 3.5, 6.3);
            Box(Pipe, SX, SY, SZ+6.68, 3.7, 3.7, .24);
        }
        Box(Bronze, HeadX, HeadY, Base+11.55, 4.45, 3.75, .52);
        Box(Marking, HeadX, HeadY, Base+12.08, .24, .24, .49);
        const FVector FeedStart(HeadX,HeadY+1.2,Base+3.2), FeedEnd(11.,10.,Grade(11.,10.)+6.2);
        Parts[Shell].Emplace((FeedEnd-FeedStart).Rotation(), (FeedEnd+FeedStart)*50.,
            FVector((FeedEnd-FeedStart).Size(), 1.34, .62));
        for (int I=1; I<4; ++I)
        {
            const FVector P = FMath::Lerp(FeedStart,FeedEnd,I*.25);
            Girder(FVector(P.X-.8,P.Y,Grade(P.X-.8,P.Y)-.3), P, .18);
            Girder(FVector(P.X+.8,P.Y,Grade(P.X+.8,P.Y)-.3), P, .18);
        }
    }
    for (int I=0; I<Count; ++I)
    {
        SiteMeshes[I]->ClearInstances();
        if (!Parts[I].IsEmpty()) SiteMeshes[I]->AddInstances(Parts[I], false, false, false);
    }
}
