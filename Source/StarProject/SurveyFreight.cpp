#include "SurveyFreight.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ASurveyFreight::ASurveyFreight()
{
    for(const TCHAR* Name:{TEXT("Cube"),TEXT("Cylinder"),TEXT("FieldCabin"),TEXT("ISOBox"),TEXT("Drill"),TEXT("Silo"),TEXT("Belt"),TEXT("Gantry"),TEXT("ServiceRoad"),TEXT("ServicePod"),TEXT("Manifold"),TEXT("GrateRun"),TEXT("BerthPanels"),TEXT("ApronPlates"),TEXT("OpsPylon"),TEXT("RefineryGate"),TEXT("TransferHall"),TEXT("BasaltBlock"),TEXT("BrokenSlab"),TEXT("Talus")})
    {
        const FString N=Name;
        const FString Path=N==TEXT("Cube") || N==TEXT("Cylinder")?TEXT("/Engine/BasicShapes/")+N:
            N==TEXT("BasaltBlock") || N==TEXT("BrokenSlab") || N==TEXT("Talus")?TEXT("/Game/Survey/Geology/")+N:TEXT("/Game/Survey/Freight/SM_")+N;
        ConstructorHelpers::FObjectFinder<UStaticMesh> Asset(*Path);
        Meshes.Add(Name,Asset.Object);
    }
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Center(TEXT("/Game/Survey/Freight/Center/SM_LogisticsCenter.SM_LogisticsCenter"));
    Meshes.Add(TEXT("LogisticsCenter"),Center.Object);
    for(const TCHAR* Name:{TEXT("Asphalt"),TEXT("Alloy"),TEXT("IceLight"),TEXT("AmberLight"),TEXT("Paint"),TEXT("ZincCladding"),TEXT("SolarRibbon"),TEXT("Bronze"),TEXT("Steel"),TEXT("Oxide")})
    {
        const FString N=Name,Prefix=N==TEXT("Oxide")?TEXT("/Game/Survey/Freight/M_"):TEXT("/Game/Survey/Port/M_");
        ConstructorHelpers::FObjectFinder<UMaterialInterface> Asset(*(Prefix+N));
        Finishes.Add(Name,Asset.Object);
    }
}
void ASurveyFreight::Initialize()
{
    if(!Catalog.IsEmpty())return;
    FFreightGround Ground; Ground.Read(GetWorld());
    Catalog=FreightCatalog::Generate(FFreightSettings::Read(),Ground);
}
int ASurveyFreight::RegionHub(int Region) const {return Catalog.IndexOfByPredicate([Region](const auto& S){return S.Hub() && S.Region==Region;});}
int ASurveyFreight::ByCode(const FString& Code) const {return Catalog.IndexOfByPredicate([&](const auto& S){return S.Code==Code;});}
int ASurveyFreight::LoadedTier(int Index) const {return Tiers.FindRef(Index);}
int ASurveyFreight::TerminalAt(FVector P) const
{
    for(const auto& Pair:Tiers) if(Pair.Value==3 && FVector::DistSquared(P,Catalog[Pair.Key].Desk())<FMath::Square(350.))return Pair.Key;
    return INDEX_NONE;
}
void ASurveyFreight::Stream(FVector P,FVector Vessel)
{
    if(P.Equals(PreviousPilot,1000.) && Vessel.Equals(PreviousVessel,1000.))return;
    PreviousPilot=P; PreviousVessel=Vessel;
    for(int I=0;I<Catalog.Num();++I)
    {
        const auto& S=Catalog[I]; const FVector C=S.Frame.GetLocation();
        const double Distance=.01*FMath::Sqrt(FMath::Min(FVector::DistSquared(C,P),FVector::DistSquared(C,Vessel)));
        const int Old=LoadedTier(I);
        const double Radius=S.Hub()?2020.:S.HalfExtent().Size();
        auto Within=[&](double Range,int Tier){return Distance<Radius+Range*(Old>=Tier?1.15:1.);};
        const int Tier=Within(600.,3)?3:Within(S.Hub()?6100.:2600.,2)?2:Within(S.Hub()?23500.:9000.,1)?1:0;
        if(Tier!=Old){
            if(AActor* A=Loaded.FindRef(I)){A->Destroy();Loaded.Remove(I);Tiers.Remove(I);LocalCollision.Remove(I);}
            if(Tier){Build(I,Tier);Tiers.Add(I,Tier);}
        }
        if(auto* Zones=LocalCollision.Find(I)){
            for(const auto& Entry:*Zones)if(auto* Layer=Entry.Get()){
                const FBox Box=Layer->Bounds.GetBox();
                const bool Near=FMath::Min(Box.ComputeSquaredDistanceToPoint(P),Box.ComputeSquaredDistanceToPoint(Vessel))<FMath::Square(48000.);
                const auto Mode=Near?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision;
                if(Layer->GetCollisionEnabled()!=Mode) Layer->SetCollisionEnabled(Mode);
            }
        }
    }
}
void ASurveyFreight::Build(int Index,int Tier)
{
    const auto& S=Catalog[Index];
    auto* A=GetWorld()->SpawnActor<AActor>();
    A->Tags.Add(FName(*S.Code));
    auto* Root=NewObject<USceneComponent>(A); A->SetRootComponent(Root);Root->SetMobility(EComponentMobility::Movable);
    Root->RegisterComponent();A->SetActorTransform(S.Frame); Loaded.Add(Index,A);
    struct FBatch {FName Mesh,Finish;bool Solid;TArray<FTransform> Transforms;};
    TMap<FString,FBatch> Batches;
    auto Instance=[&](FName Mesh,FName Finish,FVector World,FQuat Rotation,FVector Size,bool Solid){
        FString Key=Mesh.ToString()+TEXT("_")+Finish.ToString()+(Solid?TEXT("_solid"):TEXT("_trim"));
        const FVector Local=S.Frame.InverseTransformPosition(World);
        if(S.Hub() && Tier==3 && Solid)
            Key+=FString::Printf(TEXT("_%d_%d"),FMath::FloorToInt(Local.X/40000.),FMath::FloorToInt(Local.Y/40000.));
        auto& Batch=Batches.FindOrAdd(Key);
        Batch.Mesh=Mesh;Batch.Finish=Finish;Batch.Solid=Solid;
        Batch.Transforms.Add(FTransform(S.Frame.GetRotation().Inverse()*Rotation,Local,Size));
    };
    const FVector XAxis=S.Frame.GetUnitAxis(EAxis::X);
    auto Form=[&](const TCHAR* Mesh,const TCHAR* Finish,double X,double Y,double Height,FVector Size,double Yaw=0.,bool Solid=true){
        const FVector P=S.At(X,Y,Height),U=P.GetSafeNormal();
        const FQuat Rot=FRotationMatrix::MakeFromZX(U,XAxis.RotateAngleAxis(Yaw,U)).ToQuat();
        Instance(Mesh,Finish,P,Rot,Size,Solid);
    };
    // Fit long paving and foundations to the triangulated ground at each module, including crossfall.
    auto Slab=[&](const TCHAR* Mat,double X,double Y,double W,double D,double H,double Lift=0.,bool Solid=true){
        const FVector Origin=S.At(X,Y);
        const FVector Along=(S.At(X+W*.5,Y)-S.At(X-W*.5,Y)).GetSafeNormal();
        const FVector Across=(S.At(X,Y+D*.5)-S.At(X,Y-D*.5)).GetSafeNormal();
        const FQuat Rot=FRotationMatrix::MakeFromXY(Along,Across).ToQuat();
        Instance(TEXT("Cube"),Mat,Origin+Origin.GetSafeNormal()*(Lift+H*.5)*100.,Rot,{W,D,H},Solid);
        if(!S.Hub() && Tier>=2 && FCString::Strcmp(Mat,TEXT("Asphalt"))==0)
        {
            const int Columns=FMath::Max(1,FMath::RoundToInt(W/12.)),Rows=FMath::Max(1,FMath::RoundToInt(D/12.));
            const FVector Tile(W/Columns/12.,D/Rows/12.,1.);
            for(int Col=0;Col<Columns;++Col)for(int Row=0;Row<Rows;++Row)
            {
                const FVector Local((Col+.5)*W/Columns-W*.5,(Row+.5)*D/Rows-D*.5,H+.008);
                Instance(TEXT("ApronPlates"),NAME_None,Origin+Origin.GetSafeNormal()*Lift*100.+Rot.RotateVector(Local*100.),Rot,Tile,false);
            }
        }
    };
    auto Kit=[&](const TCHAR* Mesh,double X,double Y,double Z=0.,double Yaw=0.,FVector Scale=FVector::OneVector){
        Form(Mesh,TEXT(""),X,Y,Z,Scale,Yaw);
    };
    auto StaffCabin=[&](double X,double Y,double Yaw,FVector Scale=FVector::OneVector){
        const FVector2D Along=FVector2D(1.,0.).GetRotated(Yaw),Across(-Along.Y,Along.X);
        const FVector Base=S.At(X,Y),Up=Base.GetSafeNormal();
        auto Foot=[&](double A,double B){return FVector2D(X,Y)+Along*(A*Scale.X)+Across*(B*Scale.Y);};
        const FVector2D Toe=Foot(-11.91,0.);
        const double Lift=FMath::Max(.035,(S.At(Toe.X,Toe.Y,.19)-Base).Dot(Up)*.01);
        Kit(TEXT("FieldCabin"),X,Y,Lift,Yaw,Scale);
        if(Tier<2)return;
        // Concrete shoes support level jacks on crossfall. Set the entrance
        // from the height at the actual first tread, where the grating meets it.
        auto Footing=[&](double A,double B,double Width,double Depth){
            const FVector2D F=Foot(A,B);
            const double H=Lift+(Base-S.At(F.X,F.Y)).Dot(Up)*.01;
            if(H>.008)Form(TEXT("Cube"),TEXT("Steel"),F.X,F.Y,H*.5,{Width*Scale.X,Depth*Scale.Y,H},Yaw);
        };
        for(double A:{-4.4,.15,4.4})for(double B:{-2.35,2.35})Footing(A,B,1.31,1.15);
        // FBX's lateral axis is reversed by the Unreal import.
        Footing(-4.3,-3.52,.94,1.01);
    };
    auto Mast=[&](double X,double Y,double H){
        Form(TEXT("Cylinder"),TEXT("Steel"),X,Y,H*.5,{H*.058,H*.058,H});
        Form(TEXT("Cube"),TEXT("Oxide"),X,Y,H*.82,{H*.11,H*.10,H*.22});
        Form(TEXT("Cube"),TEXT("IceLight"),X,Y,H,{H*.13,H*.13,H*.045},0,false);
    };
    if(S.Hub())
    {
        for(double Y:{-810.,0.,810.})
        {
            for(double X:{-1100.,1100.})
            {
                // Warehouses and portal cranes identify the berth groups from orbit.
                for(int Bay=-2;Bay<=2;++Bay)
                    Kit(TEXT("TransferHall"),X+Bay*78.,Y+270.,0.,90.,{1.84,1.047,1.14});
                Kit(TEXT("Gantry"),X,Y+105.,0,0,FVector(2.4,2.4,2.1));

            }
        }
        for(double X:{-1440.,1440.})for(double Y:{-1290.,1290.})Mast(X,Y,83.);
        // The interchange fits between the main berth and the southern cargo bank.
        const FVector2D Center=FreightCatalog::InterchangeOffset;
        Kit(TEXT("LogisticsCenter"),Center.X,Center.Y);
        if(Tier==3){
            const FVector Anchor=S.At(Center.X,Center.Y);
            const FQuat Basis=FRotationMatrix::MakeFromZX(Anchor.GetSafeNormal(),XAxis).ToQuat();
            auto Flood=[&](FVector Mount,FVector Aim,FLinearColor Color,float Lumens,float Range){
                auto* Light=NewObject<USpotLightComponent>(A);
                Light->SetupAttachment(Root);Light->RegisterComponent();
                Light->SetWorldLocationAndRotation(Anchor+Basis.RotateVector(Mount*100.),Basis*(Aim-Mount).Rotation().Quaternion());
                Light->SetIntensityUnits(ELightUnits::Lumens);Light->SetIntensity(Lumens);Light->SetLightColor(Color);
                Light->SetInnerConeAngle(22.f);Light->SetOuterConeAngle(48.f);Light->SetAttenuationRadius(Range*100.f);
                Light->SetCastShadows(false);Light->SetSourceRadius(65.f);Light->SetSpecularScale(.12f);Light->MaxDrawDistance=85000.f;
            };
            for(double Side:{-1.,1.}){
                Flood({43.5,-1.45+Side*4.7,63.2},{43.5,-1.45+Side*2.2,50.},FLinearColor(1.f,.80f,.53f),6700.f,32.f);
                Flood({-7.,Side*19.,23.},{-17.,Side*31.,7.},FLinearColor(1.f,.82f,.60f),4600.f,42.f);
                Flood({-34.,Side*54.,13.},{-17.,Side*65.,5.},FLinearColor(.64f,.80f,1.f),3600.f,36.f);
            }
        }
        Kit(TEXT("RefineryGate"),0.,92.,0.,90.);
        StaffCabin(53.,49.,90.);
        if(Tier>=2){
            Slab(TEXT("Asphalt"),0.,66.,34.,72.,.18);
            for(int Segment=0;Segment<6;++Segment){
                const double Y=36.+Segment*12.;
                const FVector Along=(S.At(0,Y+6.)-S.At(0,Y-6.)).GetSafeNormal();
                const FVector Across=(S.At(-8.,Y)-S.At(8.,Y)).GetSafeNormal();
                Instance(TEXT("ServiceRoad"),NAME_None,S.At(0,Y,.22),
                    FRotationMatrix::MakeFromXY(Along,Across).ToQuat(),{1.,1.97,1.},false);
            }
        }
        if(Tier>=2)
        {
            for(double Y:{-810.,0.,810.}){
                for(int I=-5;I<=5;++I)Slab(TEXT("Asphalt"),I*251.,Y+62.,251.1,67.,.14);
                for(double X:{-960.,960.}){
                    Slab(TEXT("Asphalt"),X,Y+126.,360.,142.,.12);
                    for(double DX:{-137.,137.})Mast(X+DX,Y+82.,21.);
                }
            }
            for(int I=-5;I<=5;++I){
                for(double Y:{-1140.,-250.,530.,1150.})Slab(TEXT("Asphalt"),I*260.,Y,260.1,24.,.15);
                for(double X:{-620.,620.})Slab(TEXT("Asphalt"),X,I*238.,24.,238.1,.15);
            }
            for(int Row=-1;Row<=1;++Row)for(int Bank:{-1,1})
            {
                const double X=Bank*350.,Y=Row*810.+180.;
                Slab(TEXT("Asphalt"),X,Y,411.,235.,.18);
                for(int Lane=0;Lane<5;++Lane)for(int Stack=0;Stack<12;++Stack)
                {
                    const double CX=X-180.+Stack*31.,CY=Y-80.+Lane*36.;
                    if(Tier==3){
                        for(int File=0;File<3;++File)for(int L=0;L<2+(Stack+Lane+File+S.Variant)%3;++L)
                            Kit(TEXT("ISOBox"),CX+File*6.5,CY+(Stack%2)*2.8,.2+L*2.62);
                    }else Form(TEXT("Cube"),TEXT("ZincCladding"),CX,CY,4.,{6.1,2.5,8.});
                }
                Kit(TEXT("Gantry"),X-220.,Y,0,90.,FVector(1.65));
            }
        }
    }
    else
    {
        const bool M=S.Scale==EFreightScale::Medium;
        const double F=S.FaceX(),Side=S.Variant%2?1.:-1.;
        const bool Rubble=S.Commodity.Contains(TEXT("aggregate")),Slabs=S.Commodity.Contains(TEXT("slab")) || S.Commodity.Contains(TEXT("ejecta"));
        const double CabinX=M?-15.:-7., CabinY=M?42.:31.;
        StaffCabin(CabinX,CabinY,90.);
        Kit(TEXT("ServicePod"),CabinX+8.9,CabinY+1.2,0.,0.);
        if(M){
            StaffCabin(6.,47.,180.);
            Kit(TEXT("ServicePod"),21.,48.,0.,90.);
        }
        Mast(M?18.:13.,M?42.:29.,M?13.:8.);
        Kit(Rubble || Slabs?TEXT("Belt"):TEXT("Drill"),F-6.,-3.,0,Slabs?25.:0.);
        if(M){
            for(int I=0;I<2+S.Variant%2;++I)Kit(TEXT("Silo"),42.+I*10.,28.);
            Kit(TEXT("Gantry"),-42.,-41.,0,0,FVector(.8));
            StaffCabin(-66.,-61.,0,{1.65,1.4,1.3});
        }
        if(Tier>=2)
        {
            // Short grating modules follow the actual ground from the ramp to the drill side.
            auto Walkway=[&](FVector2D From,FVector2D To,double Lift){
                const FVector2D Delta=To-From;
                const double Length=Delta.Size();
                const int Count=FMath::Max(1,FMath::RoundToInt(Length/4.));
                const double Yaw=FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X));
                for(int J=0;J<Count;++J){
                    const FVector2D Where=From+Delta*((J+.5)/Count);
                    Kit(TEXT("GrateRun"),Where.X,Where.Y,Lift,Yaw,{Length/(4.*Count),1.,1.});
                }
            };
            const double SpineY=M?27.:16.6;
            Walkway({CabinX,CabinY-12.},{CabinX,SpineY},.19);
            Walkway({CabinX,SpineY},{CabinX,13.},.19);
            Walkway({CabinX,SpineY},{F-8.,SpineY},.19);
            Walkway({F-8.,SpineY},{F-8.,4.},.18);
            if(M){
                Walkway({18.,SpineY},{18.,47.},.19);
                // The orange cabin court and the pump rows share a continuous
                // grating loop, as seen from the air in the outpost reference.
                Walkway({23.,SpineY},{23.,54.},.19);
                Walkway({23.,54.},{F-8.,54.},.19);
                Walkway({F-8.,54.},{F-8.,SpineY},.19);
            }
            for(int J=0;J<(M?6:3);++J)
                Kit(TEXT("Manifold"),F-14.+(J%3)*7.3,SpineY+5.4+(J/3)*7.2,0.,45.+S.Variant*15.);
            if(M){
                for(int Row=0;Row<2;++Row)for(int Col=0;Col<3;++Col)
                    Kit(TEXT("Manifold"),42.+Col*8.,43.+Row*6.,0.,45.+Row*90.);
                // A smaller armoured service apron opens off the cabin court.
                // The registered ship berth and its approach corridor stay clear.
                const FVector Base=S.At(-45.,49.);
                const FQuat Slope=FRotationMatrix::MakeFromXY(S.At(-28.,49.)-S.At(-62.,49.),
                    S.At(-45.,61.)-S.At(-45.,37.)).ToQuat();
                const FVector Normal=Slope.GetUpVector();
                Instance(TEXT("Cube"),TEXT("Asphalt"),Base+Normal*8.,Slope,{34.,24.,.16},true);
                Instance(TEXT("BerthPanels"),NAME_None,Base+Normal*18.,Slope,{34./36.,24./26.,1.},false);
                Walkway({-29.,SpineY},{-29.,38.},.19);
            }
            Slab(TEXT("Asphalt"),M?44.:30.,-3.,M?63.:29.,10.,.15);
            Slab(TEXT("Steel"),M?35.:24.,M?5.:-9.,3.8,M?49.:18.,.12);
            Slab(TEXT("Asphalt"),M?-14.:4.,M?30.:21.,M?60.:19.,M?23.:16.,.12);
            Slab(TEXT("Alloy"),2.,M?23.:16.,2.8,M?23.:9.,.18);
            // Low retaining benches flank the extraction cut. The open end feeds the belt.
            for(int I=-3;I<=3;++I){
                const double Angle=I*.43;
                Form(TEXT("Cube"),TEXT("Bronze"),F+11.*FMath::Cos(Angle),11.*FMath::Sin(Angle),.45,{.95,5.2,.9},FMath::RadiansToDegrees(Angle));
                Form(TEXT("Cube"),TEXT("Alloy"),F+13.*FMath::Cos(Angle),13.*FMath::Sin(Angle),1.,{.6,5.8,2.},FMath::RadiansToDegrees(Angle));
            }
            Slab(TEXT("Asphalt"),M?-39.:24.,M?-40.:-16.,M?73.:31.,M?32.:15.,.13);
            const int Layout=S.Variant%3;
            const double StoreX=M?-66.:22.,StoreY=M?-50.:-20.;
            if(Layout!=0)Slab(TEXT("Asphalt"),StoreX+(M?22.:5.),StoreY-(M?8.:5.),M?42.:16.,M?15.:8.,.14);
            Kit(TEXT("Belt"),F-20.,-5.,0,180.);
            if(Slabs){
                // A horizontal rail carriage drives a vertical cutting wheel into the slab.
                for(double Y:{2.5,5.5})Slab(TEXT("Steel"),F,Y,10.,.3,.25);
                Form(TEXT("Cube"),TEXT("Oxide"),F,4.,1.8,{4.5,3.6,3.1});
                const FVector Saw=S.At(F+2.6,2.,2.);
                Instance(TEXT("Cylinder"),TEXT("Alloy"),Saw,S.Frame.GetRotation()*FQuat(FVector::XAxisVector,PI/2),{4.,4.,.38},true);
            }else if(Rubble){
                Slab(TEXT("Oxide"),F-5.,0.,6.,6.,2.);
                for(int J=-3;J<=3;++J)Slab(TEXT("Steel"),F-5.+J*.7,0.,.26,6.2,.46,2.);
            }
            if(M)Kit(TEXT("Belt"),49.,8.,0,63.,{1.35,1.,1.3});
            const int Columns=M?7:2;
            for(int I=0;I<(M?14:4)+Layout;++I){
                const int Row=I/Columns,Col=I%Columns;
                const double Offset=Layout==1?Row*2.:0.;
                const double X=StoreX+Col*8.+Offset;
                const double Y=StoreY+Row*(M?6.:4.)-(Layout==2 && Col<Columns/2?5.:0.);
                Kit(TEXT("ISOBox"),X,Y,.16);
                if(Layout && (Col+Row+S.Variant)%3==0)Kit(TEXT("ISOBox"),X,Y,2.78);
            }
            for(int I=0;I<(M?14:8);++I){
                const double Angle=I*2.399+S.Variant;
                Kit(Slabs?TEXT("BrokenSlab"):Rubble?TEXT("Talus"):TEXT("BasaltBlock"),
                    F+FMath::Cos(Angle)*(4.+I*.56),FMath::Sin(Angle)*(4.+I*.42),-.2,I*47.,FVector(1.25+I%4*.4));
            }
            for(int I=0;I<3;++I)
            {
                Form(TEXT("Cylinder"),TEXT("Steel"),-18.+I*4.,Side*(M?57.:29.),.98,{.55,.55,1.96});
                Form(TEXT("Cube"),TEXT("SolarRibbon"),-18.+I*4.,Side*(M?57.:29.),2.,{3.6,4.8,.3},0);
            }
            Kit(TEXT("ISOBox"),-22.,Side*(M?57.:29.),0.,90.,{.78,.85,.94});
            if(Tier==3)for(int I=0;I<8;++I)
                Slab(TEXT("Steel"),F-27.-I*2.1,-5.+Side*.8,1.4,.48,.035,.10,false);
        }
    }
    // Level primary deck carries both skid probes, stairs and the terminal aisle.
    int Berth=0;
    for(FVector2D C:S.Berths())
    {
        const FVector P=S.Pad(Berth++),U=P.GetSafeNormal();
        const FQuat Q=FRotationMatrix::MakeFromZX(U,XAxis).ToQuat();
        const FVector2D Half=S.BerthHalfExtent();
        const double W=2.*Half.X,D=2.*Half.Y;
        auto OnDeck=[&](const TCHAR* Mat,FVector Local,FVector Size,bool Solid){
            Instance(TEXT("Cube"),Mat,P+Q.RotateVector(Local*100.),Q,Size,Solid);
        };
        OnDeck(TEXT("Asphalt"),{0,0,-1.},{W,D,2.},true);
        if(Tier>=2)Instance(TEXT("BerthPanels"),NAME_None,P+U*.8,Q,{W/36.,D/26.,1.},false);
        const TCHAR* Stripe=S.District%3==1?TEXT("Oxide"):S.District%3==2?TEXT("Bronze"):TEXT("Paint");
        OnDeck(Stripe,{W*.5-1.,0,.026},{.5,D-3.,.05},false);
        if(Tier>=2)for(double Side:{-1.,1.})
        {
            OnDeck(TEXT("Paint"),{0,Side*(D*.5-1.2),.025},{W-2.,.28,.05},false);
            for(int I=-2;I<=2;++I)OnDeck(TEXT("IceLight"),{W*.21*I,Side*(D*.5-.45),.075},{1.3,.35,.15},false);
            for(int I=1;I<=4;++I)
                Form(TEXT("Cube"),TEXT("AmberLight"),C.X-W*.5-I*8.,C.Y+Side*(D*.5-1.),.24,{1.5,.48,.48},0,false);
        }
        if(Tier!=3)continue;
        for(int I=-2;I<=2;++I)OnDeck(TEXT("Alloy"),{I*2.85,0,.012},{1.5,.22,.025},false);
        if(Berth!=1)continue;
        const double Y=S.Hub()?24.:10.;
        OnDeck(TEXT("Steel"),{2.2,Y+1.25,.68},{1.9,.55,1.36},true);
        OnDeck(TEXT("SolarRibbon"),{2.2,Y+.94,1.18},{1.7,.06,.75},false);
        OnDeck(TEXT("AmberLight"),{2.2,Y+.90,1.49},{1.5,.05,.055},false);
        auto Sign=[&](FString Value,FVector World,double Size,double Yaw){
            auto* T=NewObject<UTextRenderComponent>(A);T->SetupAttachment(Root);T->RegisterComponent();
            T->SetWorldLocationAndRotation(World,Q*FRotator(0,Yaw,0).Quaternion());
            T->SetText(FText::FromString(Value));T->SetHorizontalAlignment(EHTA_Center);
            T->SetTextMaterial(LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/UnlitText")));
            T->SetWorldSize(Size);T->SetTextRenderColor(FColor(255,215,147));T->SetCullDistance(50000.);
        };
        Sign(S.Code+TEXT("  /  ")+(S.Hub()?TEXT("DISPATCH"):TEXT("ASSAY")),P+Q.RotateVector(FVector(220,(Y+.90)*100.,134.)),18.,-90.);
        const double SX=S.Hub()?19.:10.5,SY=S.Hub()?43.:S.Scale==EFreightScale::Medium?22.:19.;
        Kit(TEXT("OpsPylon"),SX,SY,0.,90.);
        Sign(S.Code+TEXT("\n")+S.Commodity,S.At(SX,SY-.34,2.55),18.,-90.);
        auto* L=NewObject<UPointLightComponent>(A);L->SetupAttachment(Root);L->RegisterComponent();
        L->SetWorldLocation(S.At(2.,Y+1.,4.));L->SetIntensity(2400.);L->SetAttenuationRadius(2300.);L->SetCastShadows(false);
    }
    for(auto& Pair:Batches){
        auto& B=Pair.Value;
        auto* Layer=NewObject<UInstancedStaticMeshComponent>(A);Layer->SetupAttachment(Root);
        Layer->SetStaticMesh(Meshes.FindRef(B.Mesh));
        if(!B.Finish.IsNone())Layer->SetMaterial(0,Finishes.FindRef(B.Finish));
        Layer->SetCollisionProfileName(TEXT("BlockAll"));Layer->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
        Layer->SetCollisionEnabled(Tier==3 && B.Solid && !S.Hub()?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
        Layer->SetCanEverAffectNavigation(false);Layer->AddInstances(B.Transforms,false,false,false);Layer->RegisterComponent();
        if(Tier==3 && B.Solid && S.Hub())LocalCollision.FindOrAdd(Index).Add(Layer);
    }
}
