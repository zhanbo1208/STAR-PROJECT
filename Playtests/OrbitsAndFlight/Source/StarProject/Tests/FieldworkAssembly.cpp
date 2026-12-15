// Geometry and shadow registration in the installed world, independent of the camera sequence.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyPort.h"
#include "../SurveyShip.h"
#include "../SurveySettlement.h"
#include "../SurveyOrbitalStation.h"
#include "../SurveyTerrain.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "StaticMeshResources.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFieldworkAssembly,"StarProject.Art.CivilMounts",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFieldworkAssembly::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    if(!TestNotNull(TEXT("Game viewport"),World))return false;
    TActorIterator<ASurveyPort> Ports(World);
    TActorIterator<ASurveyShip> Ships(World);
    if(!TestTrue(TEXT("Installed apron and launch"),bool(Ports) && bool(Ships)))return false;
    auto CheckDepth=[&](UStaticMeshComponent* Colour,UStaticMeshComponent* Depth)
    {
        if(!Colour || !Depth || !Colour->GetStaticMesh() || !Depth->GetStaticMesh())
        {
            AddError(TEXT("Missing registered shadow geometry"));
            return;
        }
        TestTrue(TEXT("Source and shadow have one transform"),
            Colour->GetComponentTransform().Equals(Depth->GetComponentTransform(),.001));
        TestTrue(TEXT("Source shades the visible image, only its companion casts"),
            Colour->bRenderInMainPass && !Colour->CastShadow && Depth->CastShadow &&
            !Depth->bRenderInMainPass && !Depth->bRenderInDepthPass && Depth->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        const auto* Actual=Depth->GetStaticMesh()->GetRenderData();
        const auto* Model=Colour->GetStaticMesh()->GetRenderData();
        if(!TestTrue(TEXT("Loaded shadow and beauty meshes"),Model && Actual && Actual->LODResources.Num()==3))return;
        for(const auto& Lod:Actual->LODResources)
            TestTrue(TEXT("Single shadow draw for each LOD"),Lod.Sections.Num()==1 && Lod.Sections[0].bCastShadow);
        const double Fraction=double(Actual->LODResources[0].GetNumTriangles())/Model->LODResources[0].GetNumTriangles();
        AddInfo(FString::Printf(TEXT("Shadow %s %.5f of source LOD0, slots %d to %d"),
            *Depth->GetStaticMesh()->GetName(),Fraction,Model->LODResources[0].Sections.Num(),Actual->LODResources[0].Sections.Num()));
        if(Colour->GetStaticMesh()->GetFName()==TEXT("MeridianExpress") || Colour->GetStaticMesh()->GetFName()==TEXT("SaloonLeaf") ||
            Colour->GetStaticMesh()->GetFName()==TEXT("MeridianPortTower") ||
            Colour->GetStaticMesh()->GetFName()==TEXT("ExchangeOpticalBench"))
        {
            uint32 Opaque=0,Glass=0;
            for(const auto& Section:Model->LODResources[0].Sections)
            {
                const auto& Finish=Colour->GetStaticMesh()->GetStaticMaterials()[Section.MaterialIndex];
                if(Finish.MaterialSlotName==TEXT("TransitGlazing") || Finish.MaterialSlotName==TEXT("Glazed") ||
                   Finish.MaterialSlotName==TEXT("EnclosurePane"))Glass+=Section.NumTriangles;
                else Opaque+=Section.NumTriangles;
            }
            TestTrue(TEXT("Safety glass is excluded from the depth companion"),Glass>0);
            TestEqual(TEXT("All opaque assembly triangles retained"),uint32(Actual->LODResources[0].GetNumTriangles()),Opaque);
        }
        else TestTrue(TEXT("Shadow keeps the opaque surface within import tolerance"),Fraction>.965 && Fraction<=1.01);
    };
    TActorIterator<ASurveyOrbitalStation> Stations(World);
    if(TestTrue(TEXT("Station registered"),bool(Stations)))
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(*Stations);
        int32 DepthCount=0;
        for(auto* Part:Parts)if(Part->ComponentHasTag(TEXT("OpaqueDepth")))
        {
            CheckDepth(Cast<UStaticMeshComponent>(Part->GetAttachParent()),Part);
            ++DepthCount;
        }
        TestEqual(TEXT("Two fixed pressure shells and four archive bays"),DepthCount,6);
    }
    auto ShipPart=[&](FName Key){return Cast<UStaticMeshComponent>(Ships->GetDefaultSubobjectByName(Key));};
    CheckDepth(ShipPart(TEXT("ArticulatedFuselage")),ShipPart(TEXT("FuselageCast")));
    CheckDepth(ShipPart(TEXT("Cockpit")),ShipPart(TEXT("CabinCast")));
    CheckDepth(ShipPart(TEXT("PressureHatch")),ShipPart(TEXT("HatchCast")));
    CheckDepth(ShipPart(TEXT("PressureCollar")),ShipPart(TEXT("CollarCast")));
    CheckDepth(ShipPart(TEXT("UpperStair")),ShipPart(TEXT("UpperStepCast")));
    CheckDepth(Cast<UStaticMeshComponent>(Ports->GetDefaultSubobjectByName(TEXT("PassengerCarriage"))),
        Cast<UStaticMeshComponent>(Ports->GetDefaultSubobjectByName(TEXT("PassengerCarShadow"))));
    CheckDepth(Cast<UStaticMeshComponent>(Ports->GetDefaultSubobjectByName(TEXT("ExpressCoachwork"))),
        Cast<UStaticMeshComponent>(Ports->GetDefaultSubobjectByName(TEXT("CoachworkShadow"))));
    int32 Bench=0;
    for(TActorIterator<ASurveySettlement> Sites(World);Sites;++Sites)
    {
        TInlineComponentArray<UStaticMeshComponent*> Fixtures(*Sites);
        for(auto* Piece:Fixtures)if(Piece->ComponentHasTag(TEXT("OpaqueDepth")))
        {
            auto* Surface=Cast<UStaticMeshComponent>(Piece->GetAttachParent());
            CheckDepth(Surface,Piece);
            if(Surface && Surface->GetStaticMesh() && Surface->GetStaticMesh()->GetFName()!=TEXT("ExchangeOpticalBench"))
                TestEqual(TEXT("Counter fittings keep every triangle"),Piece->GetStaticMesh()->GetNumTriangles(0),
                    Surface->GetStaticMesh()->GetNumTriangles(0));
            ++Bench;
        }
    }
    TestEqual(TEXT("Reception counter, lockers and optical bench"),Bench,10);
    int32 Hinges=0,Saloon=0,Towers=0;
    TInlineComponentArray<UStaticMeshComponent*> Hardware(*Ships);
    for(auto* Part:Hardware)if(Part->ComponentHasTag(TEXT("OpaqueDepth")))
    {
        if(const UStaticMesh* Mesh=Part->GetStaticMesh())
        {
            const FName Key=Mesh->GetFName();
            if(Key==TEXT("CabinOccluder") || Key==TEXT("HatchOccluder") || Key==TEXT("FuselageOccluder") ||
               Key==TEXT("UpperStepOccluder") || Key==TEXT("CollarOccluder"))continue;
        }
        CheckDepth(Cast<UStaticMeshComponent>(Part->GetAttachParent()),Part);
        ++Hinges;
    }
    TestEqual(TEXT("Four gear sets, twenty shutters, four stair links, three hand controls"),Hinges,39);
    TInlineComponentArray<UStaticMeshComponent*> CarParts(*Ports);
    for(auto* Part:CarParts)if(Part->ComponentHasTag(TEXT("OpaqueDepth")) &&
        !Part->IsA<UInstancedStaticMeshComponent>() && Part->GetFName()!=TEXT("PassengerCarShadow") &&
        Part->GetFName()!=TEXT("CoachworkShadow"))
    {
        CheckDepth(Cast<UStaticMeshComponent>(Part->GetAttachParent()),Part);
        if(Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName()==TEXT("TowerOccluder"))++Towers;
        else ++Saloon;
    }
    TestEqual(TEXT("One service tower envelope"),Towers,1);
    TestEqual(TEXT("18 shelters, upper frame, rack, two leaves, carriage lights, upper rail, four axles and two bolsters"),Saloon,30);
    TMap<FName,UHierarchicalInstancedStaticMeshComponent*> Layers;
    TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Groups(*Ports);
    for(auto* Group:Groups)
    {
        const UStaticMesh* Asset=Group->GetStaticMesh();
        if(!Asset)continue;
        Layers.Add(Asset->GetFName(),Group);
        if(!Group->ComponentHasTag(TEXT("Fieldwork")))continue;
        TestTrue(TEXT("Dressing never changes traversal"),Group->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        TestTrue(TEXT("Native LODs on each new family"),Asset->GetNumLODs()==3);
        for(int32 I=0;I<Group->GetNumMaterials();++I)TestNotNull(TEXT("Every finish resolves"),Group->GetMaterial(I));
    }
    auto* Plots=Cast<UHierarchicalInstancedStaticMeshComponent>(Ports->GetDefaultSubobjectByName(TEXT("BlockDeck")));
    if(!TestNotNull(TEXT("Built terrace layer"),Plots))return false;
    const FBox Pad=Plots->GetStaticMesh()->GetBoundingBox();
    TArray<FTransform> GradePlanes;
    for(int32 I=0;I<Plots->GetInstanceCount();++I)
    {
        FTransform T;Plots->GetInstanceTransform(I,T);GradePlanes.Add(T);
    }
    int32 Fittings=0,BadPads=0;
    double Worst=0.,Least=DBL_MAX;
    for(const TCHAR* Key:{TEXT("SenderBay"),TEXT("CoolingCourt"),TEXT("DryCooler"),TEXT("FreightSlip"),TEXT("DistrictHeader")})
    {
        auto* Group=Layers.FindRef(FName(Key));
        if(!TestNotNull(Key,Group))continue;
        const auto Box=Group->GetStaticMesh()->GetBoundingBox();
        for(int32 I=0;I<Group->GetInstanceCount();++I)
        {
            FTransform T;Group->GetInstanceTransform(I,T);
            int32 Matches=0;
            for(const FTransform& D:GradePlanes)
            {
                if(FVector::DistSquaredXY(T.GetLocation(),D.GetLocation())>FMath::Square(40000.))continue;
                const FVector P=D.InverseTransformPosition(T.GetLocation());
                if(P.X<Pad.Min.X || P.X>Pad.Max.X || P.Y<Pad.Min.Y || P.Y>Pad.Max.Y)continue;
                ++Matches;
                for(double X:{Box.Min.X,Box.Max.X})for(double Y:{Box.Min.Y,Box.Max.Y})
                {
                    const FVector Corner=D.InverseTransformPosition(T.TransformPosition({X,Y,0.}));
                    const FVector Size=D.GetScale3D();
                    Least=FMath::Min3(Least,FMath::Min(Pad.Max.X-Corner.X,Corner.X-Pad.Min.X)*Size.X,
                                      FMath::Min(Pad.Max.Y-Corner.Y,Corner.Y-Pad.Min.Y)*Size.Y);
                    Worst=FMath::Max(Worst,FMath::Abs(Corner.Z-Pad.Max.Z)*Size.Z);
                }
            }
            if(Matches!=1 && ++BadPads<5)AddError(FString::Printf(TEXT("%s %d has %d supporting pads"),Key,I,Matches));
            ++Fittings;
        }
    }
    TestEqual(TEXT("Each service fitting has one supporting parcel"),BadPads,0);
    if(Least!=DBL_MAX)AddInfo(FString::Printf(TEXT("Ground survey: %d yard fittings, minimum setback %.3f m, grade error max %.4f cm"),Fittings,Least*.01,Worst));
    TestTrue(TEXT("Loading accesses and pump seats"),Fittings>300 && Least!=DBL_MAX && Least>524.5 && Worst<.5);
    // Match every bearing surface to the pre-existing public pad frame. The
    // material's station number selects the active stand and its wear pattern.
    const auto ToPort=Ports->GetActorTransform().Inverse();
    int32 Addresses=0;
    for(const TCHAR* Key:{TEXT("SurveyStand"),TEXT("FreightStand")})
    {
        auto* Group=Layers.FindRef(FName(Key));
        if(!TestNotNull(TEXT("Landing surface"),Group))return false;
        const int32 Count=Group->GetInstanceCount();
        if(!TestEqual(TEXT("Bearing identifiers"),Group->PerInstanceSMCustomData.Num(),3*Count))return false;
        for(int32 J=0;J<Count;++J)
        {
            FTransform At;Group->GetInstanceTransform(J,At);
            const int32 Id=FMath::RoundToInt(Group->PerInstanceSMCustomData[J*3+2]);
            if(!TestTrue(TEXT("Original approach address"),Id>=0 && Id<19))return false;
            Addresses|=1<<Id;
            const FVector Registered=ToPort.TransformPosition(Ports->PadPosition(Id));
            TestTrue(TEXT("Original touchdown inlay within 1 mm"),Registered.Equals(At.GetLocation(),.1));
        }
    }
    TestEqual(TEXT("All 19 original pads"),Addresses,(1<<19)-1);
    auto* Trench=Layers.FindRef(TEXT("ApronGrate"));
    auto* Cover=Layers.FindRef(TEXT("ApronInterceptor"));
    if(!TestNotNull(TEXT("Slot drain"),Trench) || !TestNotNull(TEXT("Inspection access"),Cover))return false;
    TestEqual(TEXT("183 metre slot drain"),Trench->GetInstanceCount()+Cover->GetInstanceCount(),61);
    const TPair<FName,int32> Services[]={
        {TEXT("HangarGuide"),6},{TEXT("TerminalVestibule"),2},{TEXT("CoreReceiver"),1},
        {TEXT("ShoreService"),1},{TEXT("ServiceLane"),1},{TEXT("HangarLoadStep"),1},{TEXT("TowerLouvres"),1}};
    for(auto Pair:Services)
    {
        const auto* Part=Layers.FindRef(Pair.Key);
        TestEqual(*Pair.Key.ToString(),Part?Part->GetInstanceCount():0,Pair.Value);
    }
    const double ApronZ=Ports->GetActorTransform().InverseTransformPosition(Ports->PadPosition(0)).Z;
    int32 Seated=0,Queries=0,Bridges=0;
    double MaxGap=0.;
    TInlineComponentArray<UStaticMeshComponent*> Tools(*Ports);
    for(const auto* Part:Tools)
    {
        const FVector P=Part->GetRelativeLocation();
        if(Part->ComponentHasTag(TEXT("ClearanceQuery")))
        {
            ++Queries;
            TestTrue(TEXT("Retained camera query"),!Part->IsVisible() && !Part->CastShadow &&
                Part->GetCollisionEnabled()==ECollisionEnabled::QueryOnly &&
                Part->GetCollisionResponseToChannel(ECC_GameTraceChannel1)==ECR_Block);
            if(FMath::Abs(P.Y)<2500.)TestTrue(TEXT("Installed instrument frame"),FMath::IsNearlyEqual(P.Z,34.,.005));
            continue;
        }
        if(!Part->ComponentHasTag(TEXT("DeckLevel")))continue;
        ++Seated;
        if(Part->GetStaticMesh()->GetFName()==TEXT("PortLoadingBridge"))++Bridges;
        TestTrue(TEXT("Visible equipment retains shadows without a second query"),Part->IsVisible() && Part->CastShadow &&
            Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        double Top=ApronZ;
        if(FMath::Abs(P.Y)>2500.)
        {
            auto* Sheds=Layers.FindRef(TEXT("MaintenanceHangar"));
            if(!TestNotNull(TEXT("Hangar workshop"),Sheds))return false;
            Top=DBL_MAX;
            for(int32 J=0;J<Sheds->GetInstanceCount();++J)
            {
                FTransform Bay;Sheds->GetInstanceTransform(J,Bay);
                const FVector Offset=Bay.InverseTransformPosition(P);
                if(FMath::Abs(Offset.X)<6400. && FMath::Abs(Offset.Y)<3400.)Top=Bay.GetLocation().Z+13.;
            }
        }
        MaxGap=FMath::Max(MaxGap,FMath::Abs(P.Z+Part->GetStaticMesh()->GetBoundingBox().Min.Z-Top));
    }
    TestEqual(TEXT("Maintenance lift count"),Bridges,1);
    TestEqual(TEXT("Apron and six workshops"),Seated,15);
    TestEqual(TEXT("Fourteen original instrument queries"),Queries,14);
    TestTrue(TEXT("All wheel and foot contacts under one millimetre"),MaxGap<.1);
    AddInfo(FString::Printf(TEXT("Stand and hangar support survey: %d tools, %d queries, worst gap %.4f cm"),Seated,Queries,MaxGap));
    auto CheckStation=[&](const TCHAR* From,const TCHAR* To,int32 Count)
    {
        auto* Colour=Layers.FindRef(FName(From));
        auto* Shade=Layers.FindRef(FName(To));
        CheckDepth(Colour,Shade);
        if(!Colour || !Shade)return;
        TestEqual(From,Colour->GetInstanceCount(),Count);
        TestEqual(To,Shade->GetInstanceCount(),Count);
        TestEqual(TEXT("All station triangles project"),Shade->GetStaticMesh()->GetNumTriangles(0),
            Colour->GetStaticMesh()->GetNumTriangles(0));
        for(int32 I=0;I<Count;++I)
        {
            FTransform T,U;
            if(!Colour->GetInstanceTransform(I,T) || !Shade->GetInstanceTransform(I,U) || !T.Equals(U,.001))
                AddError(FString::Printf(TEXT("%s lost its shade at %d"),From,I));
        }
    };
    for(const TCHAR* Key:{TEXT("FreightStand"),TEXT("SurveyStand"),TEXT("LandingApron")})
    {
        auto* Original=Layers.FindRef(FName(Key));
        if(!TestNotNull(Key,Original))return false;
        TestTrue(TEXT("Paved apron instanced"),Original->GetInstanceCount()>0);
        CheckStation(Key,*(FString(Key)+TEXT("Occluder")),Original->GetInstanceCount());
    }
    CheckStation(TEXT("RailGuideway"),TEXT("GuideOccluder"),602);
    CheckStation(TEXT("ConcourseSteps"),TEXT("StepOccluder"),2);
    CheckStation(TEXT("StepLanding"),TEXT("SillOccluder"),2);
    CheckStation(TEXT("PlatformEdge"),TEXT("EdgeOccluder"),16);
    auto* Bays=Layers.FindRef(TEXT("MeridianAvenueBay"));
    auto* Depth=Layers.FindRef(TEXT("AvenueOccluder"));
    CheckDepth(Bays,Depth);
    auto* Relays=Layers.FindRef(TEXT("RelayCabinet"));
    auto* Walks=Layers.FindRef(TEXT("LoadingCurb"));
    if(!Bays || !Depth || !Relays || !Walks){AddError(TEXT("Incomplete station assembly"));return false;}
    TestEqual(TEXT("One cabinet per relay site"),Relays->GetInstanceCount(),Bays->GetInstanceCount());
    TestEqual(TEXT("Every sunshade and bench retains a shadow"),Depth->GetInstanceCount(),Bays->GetInstanceCount());
    for(int32 I=0;I<Bays->GetInstanceCount();++I)
    {
        FTransform Base,Projector,Relay;
        Bays->GetInstanceTransform(I,Base);
        Depth->GetInstanceTransform(I,Projector);
        Relays->GetInstanceTransform(I,Relay);
        if(!Base.Equals(Projector,.01) || FVector::Dist(Base.TransformPosition({775.,-880.,7.}),Relay.GetLocation())>.25)
            AddError(FString::Printf(TEXT("Bay %d off its original utility base"),I));
    }
    auto Grade=[](double E,double N)
    {
        const FVector Up=FVector(SurveyTerrain::MeanRadius,E*100.,N*100.).GetSafeNormal();
        return (Up.X*SurveyTerrain::GroundRadius(Up)-SurveyTerrain::MeanRadius)*.01;
    };
    double MaxRise=-100.,MinRise=100.;
    for(int I=0;I<Walks->GetInstanceCount();++I)
    {
        FTransform At;Walks->GetInstanceTransform(I,At);
        for(double X:{-.5,0.,.5})for(double Y:{-7.55,0.,9.45})
        {
            const FVector P=At.TransformPosition(FVector(X,Y,.075)*100.)*.01;
            const double Rise=P.Z-Grade(P.X,P.Y);
            MaxRise=FMath::Max(MaxRise,Rise);MinRise=FMath::Min(MinRise,Rise);
        }
    }
    AddInfo(FString::Printf(TEXT("%d avenue bays, %d loading terraces, nine point clearances %.2f..%.2f cm"),
        Bays->GetInstanceCount(),Walks->GetInstanceCount(),MinRise*100.,MaxRise*100.));
    TestTrue(TEXT("Terrace seats penetrate terrain and their tops stay clear"),MinRise>-.002 && MaxRise<.33);
    return true;
}
#endif
