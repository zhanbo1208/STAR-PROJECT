#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyFreight.h"
#include "../SurveyMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "StaticMeshResources.h"
#include "UnrealClient.h"

namespace
{
using FCenterLayer=UInstancedStaticMeshComponent;
TArray<FCenterLayer*> Layers(UWorld* World,const FString& Code)
{
    TArray<FCenterLayer*> Found;
    for(TActorIterator<AActor> It(World);It;++It){
        if(!It->ActorHasTag(FName(*Code)))continue;
        TInlineComponentArray<FCenterLayer*> Parts(*It);
        for(auto* Part:Parts)
            if(Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName()==TEXT("SM_LogisticsCenter"))Found.Add(Part);
    }
    return Found;
}
void Later(double Seconds,TFunction<void()> Callback)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Callback),Seconds));
}
bool Mask(UWorld* World,FCenterLayer* Mesh,const FVector& Eye,const FQuat& Rotation,double Width,int W,int H,const FString& Path)
{
    auto* Actor=World->SpawnActor<ASceneCapture2D>();
    auto* Capture=Actor->GetCaptureComponent2D();
    Capture->bCaptureEveryFrame=false;Capture->bCaptureOnMovement=false;
    Actor->SetActorLocationAndRotation(Eye,Rotation);
    auto* RT=NewObject<UTextureRenderTarget2D>(Actor);
    RT->ClearColor=FLinearColor::Black;RT->InitCustomFormat(W,H,PF_A32B32G32R32F,true);RT->UpdateResourceImmediate();
    Capture->TextureTarget=RT;
    if(Width>0.){Capture->ProjectionType=ECameraProjectionMode::Orthographic;Capture->OrthoWidth=Width*100.f;}
    else{Capture->ProjectionType=ECameraProjectionMode::Perspective;Capture->FOVAngle=-Width;}
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowOnlyComponent(Mesh);Capture->CaptureSource=SCS_SceneDepth;
    Capture->CaptureScene();
    TArray<FLinearColor> Depth;
    const bool Read=RT->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Depth,FReadSurfaceDataFlags(RCM_MinMax));
    TArray<FColor> Pixels;int Count=0;
    if(Read){
        Pixels.Reserve(Depth.Num());
        for(const auto& Pixel:Depth){
            // Orthographic captures have a finite clear-depth plane. Perspective
            // distance probes need the full float range out to the remote LOD.
            const float D=Pixel.R;const bool Solid=D>1.f && D<(Width>0.?60000.f:4000000.f);
            Count+=Solid;Pixels.Add(Solid?FColor::White:FColor::Black);
        }
    }
    Actor->Destroy();
    return Read && Count>12 && Count<W*H && FImageUtils::SaveImageByExtension(*Path,FImageView(Pixels.GetData(),W,H));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenterSurvey,"StarProject.Freight.CenterSurvey",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FCenterSurvey::RunTest(const FString&)
{
    auto* W=GEngine->GameViewport->GetWorld();auto* PC=W->GetFirstPlayerController();
    auto* P=CastChecked<ASurveyPawn>(PC->GetPawn());auto* Network=P->Freight.Get();
    FString Dir=FPaths::ProjectSavedDir()/TEXT("LogisticsCenter");
    FParse::Value(FCommandLine::Get(),TEXT("FreightEvidence="),Dir);
    IFileManager::Get().MakeDirectory(*Dir,true);
    const FTransform Previous=P->GetActorTransform();const bool HUD=PC->GetHUD()->bShowHUD;
    PC->GetHUD()->bShowHUD=false;
    auto* Cam=W->SpawnActor<ACameraActor>();
    auto* Lens=Cam->GetCameraComponent();Lens->SetConstraintAspectRatio(false);
    FString Sample;
    FParse::Value(FCommandLine::Get(),TEXT("FreightCenterSample="),Sample);
    TSet<FString> Checked;
    for(const FFreightSite& Site:Network->Sites()){
        if(!Site.Hub() || (!Sample.IsEmpty() && Site.Code!=Sample))continue;
        const FFreightSite S=Site;
        const auto Offset=FreightCatalog::InterchangeOffset;
        const FVector Origin=S.At(Offset.X,Offset.Y),Up=Origin.GetSafeNormal();
        const FQuat Basis=FRotationMatrix::MakeFromZX(Up,S.Frame.GetUnitAxis(EAxis::X)).ToQuat();
        auto Pos=[=](FVector M){return Origin+Basis.RotateVector(M*100.);};
        for(double Range:{14000.,4500.,200.,34000.,200.}){
            const FVector Pilot=Pos({0.,0.,Range});
            Network->Stream(Pilot,Pilot);
            const auto Items=Layers(W,S.Code);
            if(Range==34000.){TestEqual(S.Code+TEXT(" unloaded"),Items.Num(),0);continue;}
            if(!TestEqual(S.Code+TEXT(" one loaded center"),Items.Num(),1))continue;
            auto* Layer=Items[0];
            TestEqual(S.Code+TEXT(" one placed instance"),Layer->GetInstanceCount(),1);
            FTransform Transform;Layer->GetInstanceTransform(0,Transform,true);
            TestTrue(S.Code+TEXT(" anchored to live ground"),Transform.GetLocation().Equals(Origin,2.));
            const auto Bounds=Layer->GetStaticMesh()->GetBoundingBox();
            const auto Half=S.HalfExtent();
            TestTrue(S.Code+TEXT(" original 8.10 km2 parcel"),Half.Equals(FVector2D(1500.,1350.),.001));
            for(FVector Corner:{Bounds.Min,Bounds.Max}){
                const FVector Local=S.Frame.InverseTransformPosition(Transform.TransformPosition(Corner))*.01;
                TestTrue(S.Code+TEXT(" center inside parcel"),FMath::Abs(Local.X)<Half.X && FMath::Abs(Local.Y)<Half.Y);
            }
            const auto* Data=Layer->GetStaticMesh()->GetRenderData();
            if(TestNotNull(S.Code+TEXT(" cooked render data"),Data)){
                TestEqual(TEXT("Four cooked LODs"),Data->LODResources.Num(),4);
                for(const auto& LOD:Data->LODResources){
                    TestEqual(TEXT("Two cooked UV channels"),LOD.VertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords(),2u);
                    TestEqual(TEXT("One material section"),LOD.Sections.Num(),1);
                }
            }
            TestTrue(TEXT("Authored finish is bound"),Layer->GetMaterial(0) && Layer->GetMaterial(0)->GetFName()==TEXT("M_CenterAlloy"));
        }
        Checked.Add(S.Code);
        const FString Prefix=Dir/S.Code;
        Later(.12,[=]{
            P->SetActorLocation(Pos({-75.,155.,65.}));Network->Stream(P->GetActorLocation(),P->ShipPosition());
            PC->SetViewTarget(Cam);Lens->SetProjectionMode(ECameraProjectionMode::Perspective);
            Lens->SetFieldOfView(64.f);
            const FVector Eye=Pos({-255.,287.,176.});
            Cam->SetActorLocationAndRotation(Eye,FRotationMatrix::MakeFromXZ(Pos({-36.,0.,15.})-Eye,Up).Rotator());
        });
        Later(1.1,[=,this]{
            FScreenshotRequest::RequestScreenshot(Prefix+TEXT("-aerial.png"),false,false);
            const auto Items=Layers(W,S.Code);
            if(!TestEqual(TEXT("Photographed instance exists"),Items.Num(),1))return;
            const auto Top=Basis*FRotationMatrix::MakeFromXZ(-FVector::ZAxisVector,-FVector::YAxisVector).ToQuat();
            const auto Side=Basis*FRotationMatrix::MakeFromXZ(-FVector::YAxisVector,FVector::ZAxisVector).ToQuat();
            TestTrue(S.Code+TEXT(" plan GPU mask"),Mask(W,Items[0],Pos({(654.-870.)*.275,(496.5-500.)*.275,278.}),Top,1308.*.275,1308,993,Prefix+TEXT("-plan.png")));
            TestTrue(S.Code+TEXT(" elevation GPU mask"),Mask(W,Items[0],Pos({21.,164.,49.5}),Side,100.,900,600,Prefix+TEXT("-side.png")));
        });
        Later(.18,[=]{
            const FVector Eye=Pos({161.,-251.,110.});
            Cam->SetActorLocationAndRotation(Eye,FRotationMatrix::MakeFromXZ(Pos({-15.,0.,23.})-Eye,Up).Rotator());
            Lens->SetFieldOfView(57.);
        });
        Later(.7,[=]{FScreenshotRequest::RequestScreenshot(Prefix+TEXT("-reverse.png"),false,false);});
        // Rotate the normal perspective game camera about its fixed optical center.
        // A single known homography then registers every depth in the moving viewport.
        for(int View=0;View<2;++View){
            const double Fov=View==0?46.:54.;
            const FVector Eye=View==0?Pos({14.,132.,63.}):Pos({-101.,-112.,83.});
            const FVector Aim=View==0?Pos({14.,0.,41.}):Pos({-36.,-44.,8.});
            const FQuat Q=FRotationMatrix::MakeFromXZ(Aim-Eye,Up).ToQuat();
            const FString Base=Prefix+FString::Printf(TEXT("-v%d"),View);
            Later(.18,[=]{Lens->SetProjectionMode(ECameraProjectionMode::Perspective);Lens->SetFieldOfView(Fov);Cam->SetActorLocationAndRotation(Eye,Q);});
            Later(.9,[=,this]{
                const auto Items=Layers(W,S.Code);const auto Size=GEngine->GameViewport->Viewport->GetSizeXY();
                if(Items.Num()==1)TestTrue(Base+TEXT(" visible surface mask"),Mask(W,Items[0],Eye,Q,-Fov,Size.X,Size.Y,Base+TEXT("-mask.png")));
            });
            for(int Frame=0;Frame<25;++Frame){
                const int Shift=Frame<5?0:Frame<15?Frame-4:24-Frame;
                Later(.035,[=]{
                    Cam->SetActorRotation(Q*FQuat(FVector::ZAxisVector,FMath::DegreesToRadians(Shift*.12)));
                });
                Later(.065,[=]{FScreenshotRequest::RequestScreenshot(Base+FString::Printf(TEXT("-%02d.png"),Frame),false,false);});
            }
        }
        // Approach and reverse through the cooked mesh's three screen-size boundaries.
        // UE's projected sphere diameter uses the larger screen projection coefficient.
        for(int Threshold=0;Threshold<3;++Threshold){
            const auto Current=Layers(W,S.Code);
            if(Current.Num()!=1){AddError(S.Code+TEXT(" missing mesh for range survey"));break;}
            const UStaticMesh* Mesh=Current[0]->GetStaticMesh();
            const auto Size=GEngine->GameViewport->Viewport->GetSizeXY();
            const double Projection=FMath::Max(1.,double(Size.X)/Size.Y)/FMath::Tan(FMath::DegreesToRadians(32.5));
            const double Distance=Mesh->GetBounds().SphereRadius*.01*Projection/Mesh->GetRenderData()->ScreenSize[Threshold+1].GetValue();
            const FVector Aim=Pos(Mesh->GetBounds().Origin*.01);
            const FVector Direction=Basis.RotateVector(FVector(-.58,.70,.49).GetSafeNormal());
            const FQuat Q=FRotationMatrix::MakeFromXZ(-Direction,Up).ToQuat();
            const FString Base=Prefix+FString::Printf(TEXT("-range%d"),Threshold);
            for(int J=0;J<9;++J){
                const int Step=J<5?J:8-J;
                const FVector Eye=Aim+Direction*(Distance*(1.12-Step*.06)*100.);
                Later(.10,[=]{
                    P->SetActorLocation(Eye);Network->Stream(Eye,Eye);
                    Cam->SetActorLocationAndRotation(Eye,Q);Lens->SetFieldOfView(65.);
                });
                Later(J==0?.90:.60,[=,this]{
                    FScreenshotRequest::RequestScreenshot(Base+FString::Printf(TEXT("-%d.png"),J),false,false);
                    if(J!=2)return;
                    const auto Items=Layers(W,S.Code);const auto Size=GEngine->GameViewport->Viewport->GetSizeXY();
                    if(TestEqual(Base+TEXT(" streamed center"),Items.Num(),1))
                        TestTrue(Base+TEXT(" distant silhouette"),Mask(W,Items[0],Eye,Q,-65.,Size.X,Size.Y,Base+TEXT("-mask.png")));
                });
                // A same-pose fixed-LOD exposure separates a mesh/material change
                // from fog, terrain contrast or a change in subpixel coverage.
                Later(.11,[=]{
                    const auto Items=Layers(W,S.Code);
                    if(Items.Num()==1)Items[0]->SetForcedLodModel(Threshold+1);
                });
                Later(.60,[=]{FScreenshotRequest::RequestScreenshot(Base+FString::Printf(TEXT("-control-%d.png"),J),false,false);});
                Later(.08,[=]{
                    const auto Items=Layers(W,S.Code);
                    if(Items.Num()==1)Items[0]->SetForcedLodModel(0);
                });
            }
        }
        AddInfo(S.Code+TEXT(" checked unload, return, all live tiers, original extent and cooked center mesh"));
    }
    TestEqual(TEXT("Requested freight centers"),Checked.Num(),Sample.IsEmpty()?FFreightSettings::Read().Hubs:1);
    Later(.15,[=]{PC->SetViewTarget(P);PC->GetHUD()->bShowHUD=HUD;P->SetActorTransform(Previous);Cam->Destroy();});
    return true;
}
#endif
