#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyFreight.h"
#include "../SurveyMode.h"
#include "../SurveyTerrain.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

namespace
{
FString Evidence()
{
    FString Folder;
    if(!FParse::Value(FCommandLine::Get(),TEXT("FreightEvidence="),Folder))Folder=FPaths::ProjectSavedDir()/TEXT("FreightSurvey");
    IFileManager::Get().MakeDirectory(*Folder,true);
    return Folder;
}
ASurveyPawn* Pilot(){return CastChecked<ASurveyPawn>(GEngine->GameViewport->GetWorld()->GetFirstPlayerController()->GetPawn());}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreightAudit,"StarProject.Freight.Catalog",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFreightAudit::RunTest(const FString&)
{
    auto* P=Pilot();auto* Network=P->Freight.Get();auto* World=P->GetWorld();
    FFreightGround Ground;Ground.Read(World);
    const auto Config=FFreightSettings::Read();
    const auto Repeat=FreightCatalog::Generate(Config,Ground);
    const auto& Sites=Network->Sites();
    TestEqual(TEXT("Requested catalog size"),Sites.Num(),Config.Hubs+Config.Small+Config.Medium);
    TestEqual(TEXT("Regenerated size"),Repeat.Num(),Sites.Num());
    if(Sites.Num()!=Repeat.Num())return false;
    TSet<FString> Codes;
    FString Manifest=TEXT("[\n");
    int Counts[3]={},Berths=0;
    for(int I=0;I<Sites.Num();++I)
    {
        auto S=Sites[I];const auto& R=Repeat[I];++Counts[int(S.Scale)];
        auto Check=[&](bool Ok,const TCHAR* Requirement){if(!Ok)AddError(S.Code+TEXT(" / ")+Requirement);};
        Check(!Codes.Contains(S.Code),TEXT("Unique code"));Codes.Add(S.Code);
        Check(S.Code==R.Code && S.Frame.Equals(R.Frame,.00001) && S.Commodity==R.Commodity && S.Variant==R.Variant,TEXT("Repeatable layout"));
        Check(FreightCatalog::Validate(S,Ground),TEXT("Terrain, municipal reserve and rock clearance"));
        const int Hub=Network->RegionHub(S.Region);Check(Hub!=INDEX_NONE,TEXT("Dispatch ownership"));
        if(Hub==INDEX_NONE)continue;
        double Nearest=DBL_MAX;
        for(int J=0;J<Sites.Num();++J)if(I!=J)
        {
            const double Spacing=FreightCatalog::DistanceKm(S.Up,Sites[J].Up);
            Nearest=FMath::Min(Nearest,Spacing);
            if(S.Hub() && Sites[J].Hub())Check(Spacing>=Config.RegionSpacingKm,TEXT("Regional hub separation"));
        }
        Check(Nearest>=Config.SeparationKm,TEXT("Minimum separation"));
        Network->Stream(S.Pad(),S.Pad());
        Check(Network->LoadedTier(I)==3,TEXT("Touchdown detail ready"));
        if(S.Hub()){
            for(double Lane:{-7.1,7.1}){
                FHitResult Hit;
                Check(!World->SweepSingleByChannel(Hit,S.At(Lane,72.,1.6),S.At(Lane,144.,1.6),S.Frame.GetRotation(),
                    ECC_GameTraceChannel1,FCollisionShape::MakeCapsule(35.,84.)),TEXT("Refinery gate pedestrian lane"));
                const bool Overhead=World->LineTraceSingleByChannel(Hit,S.At(Lane,82.,12.),S.At(Lane,82.,5.),ECC_GameTraceChannel1);
                const auto* Lintel=Cast<UStaticMeshComponent>(Hit.GetComponent());
                Check(Overhead && Lintel && Lintel->GetStaticMesh() && Lintel->GetStaticMesh()->GetFName()==TEXT("SM_RefineryGate"),
                      TEXT("Signed gate lintel above open lane"));
            }
        }else{
            const bool Medium=S.Scale==EFreightScale::Medium;
            const double X=Medium?-15.:-7.,Y=Medium?42.:31.;
            const FVector Base=S.At(X,Y);
            for(double Offset:{-11.5,-9.,-7.,-6.1}){
                const FVector Axis=FVector::VectorPlaneProject(S.Frame.GetUnitAxis(EAxis::Y),Base.GetSafeNormal()).GetSafeNormal();
                const FVector Spot=Base+Axis*Offset*100.;
                FHitResult Hit;
                const bool Found=World->LineTraceSingleByChannel(Hit,Spot+S.Up*320.,Spot-S.Up*30.,ECC_GameTraceChannel1);
                const auto* Mesh=Cast<UStaticMeshComponent>(Hit.GetComponent());
                const bool Supported=Found && Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName()==TEXT("SM_FieldCabin") &&
                    Hit.ImpactNormal.Dot(S.Up)>.95;
                if(!Supported)AddError(FString::Printf(TEXT("%s / ramp %.1f m, surface %s, normal %.4f, relative height %.2f cm"),*S.Code,
                    Offset,*GetNameSafe(Mesh?Mesh->GetStaticMesh():nullptr),Hit.ImpactNormal.Dot(S.Up),(Hit.ImpactPoint-Spot).Dot(S.Up)));
            }
        }
        const auto Pads=S.Berths();
        for(int J=0;J<Pads.Num();++J)
        {
            ++Berths;
            const FVector C=S.Pad(J),U=C.GetSafeNormal(),X=S.Frame.GetUnitAxis(EAxis::X),Y=S.Frame.GetUnitAxis(EAxis::Y);
            Network->Stream(C,C);
            const FQuat Q=FRotationMatrix::MakeFromZX(U,X).ToQuat();
            for(double Along:{-575.5,284.5})for(double Across:{-119.,119.}){
                const FVector Foot=C+X*Along+Y*Across;
                FHitResult Hit;
                const bool Found=World->LineTraceSingleByChannel(Hit,Foot+U*350.,Foot-U*70.,ECC_GameTraceChannel1);
                Check(Found && FMath::Abs((Hit.ImpactPoint-Foot).Dot(U))<5. && Hit.ImpactNormal.Dot(U)>.999,TEXT("Level skid support"));
            }
            FHitResult Hit;
            Check(!World->SweepSingleByChannel(Hit,C-X*35000.+U*2520.,C+U*240.,Q,ECC_GameTraceChannel1,
                FCollisionShape::MakeBox(FVector(950.,292.,215.))),TEXT("Full folded hull on 350 m approach"));
            Check(!World->SweepSingleByChannel(Hit,C+X*220.-Y*320.+U*109.,C+X*220.-Y*(S.Hub()?2400.:1000.)+U*109.,
                Q,ECC_GameTraceChannel1,FCollisionShape::MakeCapsule(32.,75.)),TEXT("Port exit to aisle"));
        }
        Manifest+=FString::Printf(TEXT("%s{\"id\":\"%s\",\"name\":\"%s\",\"scale\":\"%s\",\"hub\":\"%s\",\"district\":%d,\"commodity\":\"%s\",\"basis\":\"%s\",\"lat\":%.8f,\"lon\":%.8f,\"heading\":%.4f,\"area_km2\":%.5f,\"nearest_km\":%.4f,\"to_hub_km\":%.4f,\"max_grade_deg\":%.5f,\"pad_grade_deg\":%.5f,\"approach_margin_m\":%.4f}"),
            I?TEXT(",\n"):TEXT(""),*S.Code,*S.Name,S.ScaleName(),*Sites[Hub].Code,S.District,*S.Commodity,*S.Evidence,
            FMath::RadiansToDegrees(FMath::Asin(S.Up.Z)),FMath::RadiansToDegrees(FMath::Atan2(S.Up.Y,S.Up.X)),S.Azimuth,
            4.*S.HalfExtent().X*S.HalfExtent().Y*1.e-6,Nearest,FreightCatalog::DistanceKm(S.Up,Sites[Hub].Up),S.MaxGrade,S.PadGrade,S.ApproachMargin);
    }
    TestEqual(TEXT("Hubs"),Counts[0],Config.Hubs);TestEqual(TEXT("Small mines"),Counts[1],Config.Small);TestEqual(TEXT("Medium mines"),Counts[2],Config.Medium);
    if(Config.Hubs==6 && Config.Small==120 && Config.Medium==36 && Sites.Num()==162)
    {
        double Closest=DBL_MAX,MaxEmpty=0.,LongestHaul=0.,ExcessHaul=0.;
        int North=0;
        for(int I=0;I<Sites.Num();++I)
        {
            North+=Sites[I].Up.Z>=0.;
            for(int J=0;J<I;++J)Closest=FMath::Min(Closest,FreightCatalog::DistanceKm(Sites[I].Up,Sites[J].Up));
            if(!Sites[I].Hub()){
                const int Hub=Network->RegionHub(Sites[I].Region);
                if(Hub==INDEX_NONE)continue;
                double NearestHub=DBL_MAX;
                for(const auto& Other:Sites)if(Other.Hub())NearestHub=FMath::Min(NearestHub,FreightCatalog::DistanceKm(Sites[I].Up,Other.Up));
                const double Haul=FreightCatalog::DistanceKm(Sites[I].Up,Sites[Hub].Up);
                LongestHaul=FMath::Max(LongestHaul,Haul);ExcessHaul=FMath::Max(ExcessHaul,Haul-NearestHub);
            }
        }
        // Sample equal solid angles independently of the generator, including
        // narrow polar caps, all longitudes and the cube face boundaries.
        for(int Row=0;Row<90;++Row)for(int Col=0;Col<180;++Col)
        {
            const double Z=(Row+.5)/45.-1.,Lon=(Col+.5)*2.*PI/180.;
            const FVector U(FMath::Sqrt(1.-Z*Z)*FMath::Cos(Lon),FMath::Sqrt(1.-Z*Z)*FMath::Sin(Lon),Z);
            double Best=-1.;
            for(const auto& S:Sites)Best=FMath::Max(Best,U.Dot(S.Up));
            MaxEmpty=FMath::Max(MaxEmpty,SurveyTerrain::MeanRadius*1.e-5*FMath::Acos(FMath::Clamp(Best,-1.,1.)));
        }
        TestTrue(TEXT("Default land coverage has no dense cluster or empty hemisphere"),
            Closest>=250. && MaxEmpty<=355. && North>=73 && North<=89);
        TestTrue(TEXT("Capacity balancing keeps each mine within a regional service area"),LongestHaul<1750. && ExcessHaul<400.);
        AddInfo(FString::Printf(TEXT("Longest assigned regional haul %.1f km, greatest excess over nearest hub %.1f km"),LongestHaul,ExcessHaul));
        AddInfo(FString::Printf(TEXT("16200 equal-area land probes; minimum station spacing %.1f km, largest sampled empty radius %.1f km; hemispheres %d / %d"),
            Closest,MaxEmpty,North,Sites.Num()-North));
    }
    Manifest+=TEXT("\n]\n");
    TestTrue(TEXT("Manifest exported"),FFileHelper::SaveStringToFile(Manifest,*(Evidence()/TEXT("stations.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
    AddInfo(FString::Printf(TEXT("Checked %d footprints, %d live berths, %d skid traces, %d full-hull sweeps; queried %d rock bounds."),Sites.Num(),Berths,4*Berths,Berths,Ground.Rocks.Num()));
    AddInfo(FString::Printf(TEXT("Checked %d personnel ramp tread contacts and %d open pedestrian lanes beneath the signed refinery gateway."),
        4*(Counts[1]+Counts[2]),2*Counts[0]));
    FFreightSettings Custom;
    Custom.Hubs=3;Custom.Small=8;Custom.Medium=4;Custom.Seed=2309;
    const auto Odd=FreightCatalog::Generate(Custom,Ground);
    TestEqual(TEXT("Non-divisible custom regional quotas"),Odd.Num(),15);
    for(int Region=0;Region<3;++Region)
    {
        int Small=0,Medium=0;
        for(const auto& Site:Odd)if(Site.Region==Region)
        {Small+=Site.Scale==EFreightScale::Small;Medium+=Site.Scale==EFreightScale::Medium;}
        TestTrue(TEXT("Each scale keeps its configured quota"),Small==2+(Region<2) && Medium==1+(Region==0));
    }
    ++Custom.Seed;
    const auto Reseeded=FreightCatalog::Generate(Custom,Ground);
    TestTrue(TEXT("Seed changes site positions while retaining identities"),Odd.Num()==15 && Reseeded.Num()==15 &&
        Odd.Last().Code==Reseeded.Last().Code && FreightCatalog::DistanceKm(Odd.Last().Up,Reseeded.Last().Up)>1.);
    Custom.Hubs=1;Custom.Small=Custom.Medium=0;
    TestEqual(TEXT("Single freight station with empty district directories"),FreightCatalog::Generate(Custom,Ground).Num(),1);
    Network->Stream(P->GetActorLocation(),P->ShipPosition());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreightViews,"StarProject.Freight.GroundSurvey",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FFreightViews::RunTest(const FString&)
{
    auto* P=Pilot();auto* W=P->GetWorld();auto* PC=W->GetFirstPlayerController();auto* N=P->Freight.Get();
    auto* Camera=W->SpawnActor<ACameraActor>();
    const FTransform Previous=P->GetActorTransform();const bool HUD=PC->GetHUD()->bShowHUD;PC->GetHUD()->bShowHUD=false;
    auto After=[](double Dt,TFunction<void()> F){FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(F),Dt));};
    const auto& Sites=N->Sites();
    int Polar=0,Seam=0,Steep=0;
    auto Edge=[](FVector V){double A[]={FMath::Abs(V.X),FMath::Abs(V.Y),FMath::Abs(V.Z)};std::sort(A,A+3);return A[2]-A[1];};
    for(int I=0;I<Sites.Num();++I){
        if(FMath::Abs(Sites[I].Up.Z)>FMath::Abs(Sites[Polar].Up.Z))Polar=I;
        if(Edge(Sites[I].Up)<Edge(Sites[Seam].Up))Seam=I;
        if(Sites[I].MaxGrade>Sites[Steep].MaxGrade)Steep=I;
    }
    for(int I:{N->ByCode(TEXT("RF-01")),N->ByCode(TEXT("R01-D1-S001")),N->ByCode(TEXT("R01-D1-M001")),Polar,Seam,Steep})
    {
        if(!Sites.IsValidIndex(I))continue;
        const auto S=Sites[I];const double Size=S.Hub()?1450.:S.Scale==EFreightScale::Medium?116.:61.;
        for(int View:{0,1,2,3}){
            if(View==3 && S.Region!=0)continue;
            After(.25,[=]{
                const bool Air=View==0;
                FVector Eye=Air?S.At(-Size*.63,-Size*1.32,Size*.94):S.At(S.Hub()?-27.:-13.,S.Hub()?-35.:-17.,2.);
                FVector Aim=Air?S.At(0,0,1.):S.At(S.Hub()?21.:21.,S.Hub()?56.:21.,S.Hub()?8.:3.5);
                if(Air && !S.Hub()){
                    // High three-quarter survey of the cabin grid, main berth
                    // and separate loading court on the original terrain.
                    Eye=S.At(Size*.10,Size*1.05,Size*1.42);
                    Aim=S.At(S.FaceX()*.13,0.,0.);
                }
                if(View==1){
                    Eye=S.Hub()?S.At(-1146.,56.,2.):S.Scale==EFreightScale::Medium?S.At(-54.,-75.,2.):S.At(18.,-29.,2.);
                    Aim=S.Hub()?S.At(-1094.,125.,13.):S.Scale==EFreightScale::Medium?S.At(-36.,-31.,6.):S.At(37.,1.,4.);
                }
                if(View==3){
                    const bool Medium=S.Scale==EFreightScale::Medium;
                    const double CX=Medium?-15.:-7.,CY=Medium?42.:31.;
                    Eye=S.Hub()?S.At(-6.,20.,2.05):S.At(CX-13.6,CY-18.7,2.05);
                    Aim=S.Hub()?S.At(0.,97.,12.6):S.At(CX,CY-1.7,3.53);
                }
                P->SetActorLocation(Air?S.At(0,0,2.):Eye);N->Stream(P->GetActorLocation(),P->ShipPosition());
                Camera->GetCameraComponent()->SetFieldOfView(Air && !S.Hub()?64.f:90.f);
                Camera->SetActorLocationAndRotation(Eye,FRotationMatrix::MakeFromXZ(Aim-Eye,S.Up).Rotator());PC->SetViewTarget(Camera);
            });
            After(1.5,[=]{FScreenshotRequest::RequestScreenshot(Evidence()/(S.Code+(View==0?TEXT("-air.png"):View==1?TEXT("-ground.png"):
                View==2?TEXT("-berth.png"):TEXT("-entry.png"))),false,false);});
        }
        AddInfo(TEXT("Rendered and visited ")+S.Code+FString::Printf(TEXT(" latitude %.3f, max slope %.3f, seam delta %.6f"),
            FMath::RadiansToDegrees(FMath::Asin(S.Up.Z)),S.MaxGrade,Edge(S.Up)));
    }
    After(.3,[=]{PC->SetViewTarget(P);PC->GetHUD()->bShowHUD=HUD;P->SetActorTransform(Previous);Camera->Destroy();});
    return true;
}
#endif
