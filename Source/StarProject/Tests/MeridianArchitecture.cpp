#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyPort.h"
#include "../SurveyTerrain.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "Materials/MaterialInterface.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMeridianArchitecture,"StarProject.Settlement.MeridianArchitecture",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FMeridianArchitecture::RunTest(const FString&)
{
    UWorld* World=GEngine->GameViewport->GetWorld();
    TActorIterator<ASurveyPort> It(World);
    if(!TestTrue(TEXT("Survey port on the loaded map"),bool(It)))return false;
    auto* Port=*It;
    using FLayer=UHierarchicalInstancedStaticMeshComponent;
    auto Layer=[=](FName Name){return CastChecked<FLayer>(Port->GetDefaultSubobjectByName(Name));};
    for(FName Name:{FName("MeridianGallery"),FName("MeridianFinTower"),FName("MeridianRotunda")}){
        auto* Body=Layer(Name);
        if(!TestNotNull(TEXT("Street wall kit loaded"),Body->GetStaticMesh().Get()))return false;
        TestTrue(*Name.ToString(),Body->GetInstanceCount()>300);
        // A cooked NullRHI game discards mesh render data. Check the actual
        // LOD resources in the graphical run, including the Windows build.
        if(!FParse::Param(FCommandLine::Get(),TEXT("NullRHI"))){
            const int Levels=Body->GetStaticMesh()->GetNumLODs();
            AddInfo(FString::Printf(TEXT("%s has %d instances and %d LODs"),*Name.ToString(),Body->GetInstanceCount(),Levels));
            TestTrue(*FString::Printf(TEXT("%s has three render LODs"),*Name.ToString()),Levels>=3);
        }
        TestEqual(TEXT("Per-parcel facade variation"),Body->NumCustomDataFloats,3);
        for(FName Slot:{FName("Glazed"),FName("Limestone")}){
            const int Index=Body->GetMaterialIndex(Slot);
            TestTrue(*FString::Printf(TEXT("%s / %s"),*Name.ToString(),*Slot.ToString()),
                Index!=INDEX_NONE && GetNameSafe(Body->GetMaterial(Index))==(Slot=="Glazed"?"M_WorkroomWindows":"M_LimeBand"));
        }
    }
    TestEqual(TEXT("Road survey"),Layer("EstateRoad")->GetInstanceCount(),5207);
    TestEqual(TEXT("One apron per active well"),Layer("LandingApron")->GetInstanceCount(),Port->HangarCount);
    TestEqual(TEXT("Rear maintenance bays"),Layer("MaintenanceHangar")->GetInstanceCount(),6);
    TestEqual(TEXT("One check-in hall per wing"),Layer("TerminalHall")->GetInstanceCount(),2);
    TestEqual(TEXT("Six parameters per terrace"),Layer("BlockDeck")->NumCustomDataFloats,6);
    const FTransform Frame=Port->GetActorTransform();
    auto Pad=[=](int I){return Frame.InverseTransformPosition(Port->PadPosition(I))*.01;};
    for(int I=0;I<Port->HangarCount;++I){
        const FVector P=Pad(I);
        FTransform T;
        Layer("LandingApron")->GetInstanceTransform(I,T);
        TestTrue(TEXT("Apron below paint and on the floor"),T.GetLocation().Equals(P*100.,1.));
        // The trim is deliberately non-colliding. Check actual rendered bounds
        // as well as the centreline traces in MeridianPort.
        const FBox Column((P+FVector(-35.,-32.,1.))*100.,(P+FVector(35.,32.,300.))*100.);
        for(auto* Part:TInlineComponentArray<FLayer*>(Port)){
            if(!Part->ComponentHasTag("MeridianExterior") || !Part->GetInstanceCount())continue;
            if(!TestNotNull(*Part->GetName(),Part->GetStaticMesh().Get()))return false;
            const FBox Bounds=Part->GetStaticMesh()->GetBoundingBox();
            for(int J=0;J<Part->GetInstanceCount();++J){
                Part->GetInstanceTransform(J,T);
                if(Column.Intersect(Bounds.TransformBy(T))){
                    AddError(FString::Printf(TEXT("Well %d obstructed by %s instance %d"),I+1,*Part->GetName(),J));
                    return false;
                }
            }
        }
    }
    FString Dir;
    if(!FParse::Value(FCommandLine::Get(),TEXT("DistrictViews="),Dir))return true;
    Dir=FPaths::ConvertRelativePathToFull(Dir);
    IFileManager::Get().MakeDirectory(*Dir,true);
    const auto* Residence=Port->Stops().FindByPredicate([](const auto& Stop){return Stop.Label==TEXT("Residence B / floor 40");});
    if(!TestNotNull(TEXT("Residential floor"),Residence))return false;
    auto* PC=World->GetFirstPlayerController();
    auto* Old=PC->GetViewTarget();
    auto* Cam=World->SpawnActor<ACameraActor>();
    auto* Lens=Cam->GetCameraComponent();
    Lens->bConstrainAspectRatio=false;
    const bool Show=PC->GetHUD()->bShowHUD;
    PC->GetHUD()->bShowHUD=false;
    PC->SetViewTarget(Cam);
    auto After=[](float Delay,TFunction<void()> Fn){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Fn),Delay));
    };
    auto Shot=[&](const TCHAR* Name,FVector Eye,FVector Aim,float FoV){
        const FString File=Dir/(FString(Name)+TEXT(".png"));
        const auto Facing=FRotationMatrix::MakeFromXZ(Frame.TransformVectorNoScale(Aim-Eye),Frame.GetUnitAxis(EAxis::Z));
        After(.12f,[=]{
            Lens->SetFieldOfView(FoV);
            Cam->SetActorLocationAndRotation(Frame.TransformPosition(Eye*100.),Facing.Rotator());
            PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        });
        After(1.7f,[=]{FScreenshotRequest::RequestScreenshot(File,false,false);});
        After(.48f,[=,this]{TestTrue(*File,IFileManager::Get().FileSize(*File)>1000);});
    };
    const FVector Trade=Port->TradeHallLocal(),Hub=Trade-FVector(0,580,0);
    const FVector Home=Residence->Local;
    Shot(TEXT("01-Plan"),{15000,-1950,8270},{15000,0,-60},72.f);
    Shot(TEXT("02-Central"),Hub+FVector(-1670,-1190,620),Hub+FVector(0,0,122),69.f);
    Shot(TEXT("03-Exchange"),Trade+FVector(-705,610,369),Trade+FVector(-115,-115,42),62.f);
    Shot(TEXT("04-West"),Home+FVector(-703,-986,362),Home+FVector(-155,-69,-41),69.f);
    Shot(TEXT("05-Window"),Home+FVector(24,83.5,1.72),Home+FVector(-69,233,-19),79.f);
    Shot(TEXT("06-Airport"),{568,-965,618},{55,217,54},63.f);
    Shot(TEXT("07-Hangars"),Pad(0)+FVector(-171,-350,199),Pad(1)+FVector(0,24,51),63.f);
    Shot(TEXT("08-Apron"),Pad(1)+FVector(-12,14,1.72),Pad(1)+FVector(2,46,7.5),74.f);
    Shot(TEXT("09-Maintenance"),Pad(5)+FVector(102,91,61),Pad(4)+FVector(0,168,8),67.f);
    Shot(TEXT("10-Approach"),{11110,-440,414},Hub+FVector(0,0,45),44.f);
    Shot(TEXT("11-Dome"),Trade+FVector(112,114,2.2),Trade+FVector(-85,-89,36),78.f);
    const FVector N=FVector(SurveyTerrain::MeanRadius,1459000.,4700.).GetSafeNormal();
    const FVector Street(14590.,47.,(N.X*SurveyTerrain::GroundRadius(N)-SurveyTerrain::MeanRadius)*.01+1.85);
    Shot(TEXT("12-Boulevard"),Street,Street+FVector(52.,25.,6.),78.f);
    Shot(TEXT("13-Airside"),Pad(4)+FVector(195,488,265),Pad(4)+FVector(0,10,54),64.f);
    Shot(TEXT("14-Roofline"),Hub+FVector(1260,802,566),Hub+FVector(-15,-370,124),63.f);
    Shot(TEXT("15-Entrance"),Pad(1)+FVector(5.5,34,1.72),Pad(1)+FVector(0,47.5,2.8),68.f);
    After(.1f,[=]{PC->SetViewTarget(Old);PC->GetHUD()->bShowHUD=Show;Cam->Destroy();});
    return true;
}
#endif
