#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "ProceduralMeshComponent.h"
#if WITH_EDITOR
#include "StaticMeshResources.h"
#endif

namespace
{
struct FInspectionView
{
    const TCHAR* Name;
    FVector From, Up;
    double Distance, PixelsPerCm;
};

// Keep the reference framing outside the game camera. Capture the live components,
// including their attached panels, clear canopy, pressure door and landing gear.
void CaptureAirframe(AActor& Ship,const FInspectionView& View,FAutomationTestBase& Test)
{
    constexpr int Width=1390,Height=790; // margin for the off-centre reference crops
    const auto Frame=Ship.GetActorTransform();
    auto* Capture=NewObject<USceneCaptureComponent2D>(&Ship);
    Capture->bCaptureEveryFrame=false;
    Capture->bCaptureOnMovement=false;
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowOnlyActorComponents(&Ship);
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetCloud(false);
    Capture->ShowFlags.SetTemporalAA(false);
    Capture->FOVAngle=FMath::RadiansToDegrees(2.*FMath::Atan(Width/(2.*View.Distance*View.PixelsPerCm)));
    auto* RT=NewObject<UTextureRenderTarget2D>(Capture);
    RT->ClearColor=FLinearColor(0,0,0,1);
    RT->InitCustomFormat(Width,Height,PF_FloatRGBA,false);
    Capture->TextureTarget=RT;
    Capture->SetWorldLocationAndRotation(Frame.TransformPosition(View.From.GetSafeNormal()*View.Distance),
        Frame.GetRotation()*FRotationMatrix::MakeFromXZ(-View.From,View.Up).ToQuat());
    Capture->RegisterComponent();
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("AirframeEvidence");
    IFileManager::Get().MakeDirectory(*Dir,true);
    for(const bool BaseColor:{false,true})
    {
        Capture->CaptureSource=BaseColor?SCS_BaseColor:SCS_SceneColorHDR;
        Capture->CaptureScene();
        TArray<FFloat16Color> Buffer;
        if(!RT->GameThread_GetRenderTargetResource()->ReadFloat16Pixels(Buffer) || Buffer.Num()!=Width*Height)
        {
            Test.AddError(TEXT("Could not read the airframe render target"));break;
        }
        TArray<FColor> Pixels;
        Pixels.Reserve(Buffer.Num());
        for(const auto& Raw:Buffer)
        {
            FLinearColor C=Raw.GetFloats();
            const float Opacity=1.f-C.A;
            if(!BaseColor){C.R=C.R/(1+C.R);C.G=C.G/(1+C.G);C.B=C.B/(1+C.B);}
            FColor Pixel=C.ToFColorSRGB();
            Pixel.A=BaseColor?255:FMath::RoundToInt(255.f*FMath::Clamp(Opacity,0.f,1.f));
            Pixels.Add(Pixel);
        }
        const FString File=Dir/(FString(View.Name)+(BaseColor?TEXT("-paint.png"):TEXT("-lit.png")));
        Test.TestTrue(TEXT("Saved native airframe comparison plate"),FImageUtils::SaveImageByExtension(*File,FImageView(Pixels.GetData(),Width,Height)));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ReliefEvidence")))
    {
        RT->InitCustomFormat(Width,Height,PF_A32B32G32R32F,false);
        Capture->CaptureSource=SCS_SceneDepth;
        Capture->CaptureScene();
        TArray<FLinearColor> Depth;
        if(RT->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Depth,FReadSurfaceDataFlags(RCM_MinMax)) && Depth.Num()==Width*Height)
        {
            TArray<FColor> Packed;
            for(const FLinearColor& P:Depth)
            {
                const int D=FMath::Abs(P.R-View.Distance)<2400. ?
                    1+FMath::RoundToInt((P.R-View.Distance+2400.)*10.) : 0;
                Packed.Emplace(D>>8,D&255,0,255);
            }
            Test.TestTrue(TEXT("Captured geometric depth in millimetres"),FImageUtils::SaveImageByExtension(
                *(Dir/(FString(View.Name)+TEXT("-depth.png"))),FImageView(Packed.GetData(),Width,Height)));
        }
        else Test.AddError(TEXT("Could not read the native geometry depth buffer"));
    }
    Capture->DestroyComponent();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAirframeRefit,"StarProject.Flight.AirframeRefit",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FAirframeRefit::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Pilot"),Pilot)) return false;
    UProceduralMeshComponent* Cover=nullptr;
    for(TActorIterator<AActor> It(World);It;++It)
        if((Cover=FindObjectFast<UProceduralMeshComponent>(*It,TEXT("PortSlidingArmour")))) break;
    if(!TestNotNull(TEXT("Sliding port armour"),Cover))return false;
    AActor* Ship=Cover->GetOwner();
    int32 CollisionFaces=0,RepeatedCorners=0;
    for(auto* Mesh:TInlineComponentArray<UProceduralMeshComponent*>(Ship))
    {
        for(int32 I=0;I<Mesh->GetNumSections();++I)
        {
            const auto* Section=Mesh->GetProcMeshSection(I);
            if(!Section || !Section->bEnableCollision)continue;
            const auto& Faces=Section->ProcIndexBuffer;
            const auto& Verts=Section->ProcVertexBuffer;
            for(int32 J=0;J+2<Faces.Num();J+=3)
            {
                const FVector3f A(Verts[Faces[J]].Position),B(Verts[Faces[J+1]].Position),C(Verts[Faces[J+2]].Position);
                ++CollisionFaces;
                if(A==B || A==C || B==C)++RepeatedCorners;
            }
        }
    }
    AddInfo(FString::Printf(TEXT("Inspected %d original ship collision triangles"),CollisionFaces));
    TestTrue(TEXT("Original ship has collision triangles"),CollisionFaces>0);
    TestEqual(TEXT("Collision triangles with repeated corners"),RepeatedCorners,0);
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("ReliefEvidence")))
    {
        TInlineComponentArray<UStaticMeshComponent*> Panels(Ship);
        int Checked=0,Invalid=0;
        for(const auto* Panel:Panels)
        {
            const UStaticMesh* Mesh=Panel->GetStaticMesh();
            if(!Mesh || !Mesh->GetName().StartsWith(TEXT("SM_Flight"))) continue;
            const auto& Data=Mesh->GetRenderData()->LODResources[0].VertexBuffers.StaticMeshVertexBuffer;
            for(uint32 I=0;I<Data.GetNumVertices();++I)
            {
                if(Data.VertexTangentX(I).SizeSquared()<.5f || Data.VertexTangentY(I).SizeSquared()<.5f) ++Invalid;
                ++Checked;
            }
        }
        AddInfo(FString::Printf(TEXT("Inspected %d exterior render vertices; %d invalid tangent frames"),Checked,Invalid));
        TestTrue(TEXT("Normal maps have a valid basis on the articulated hull"),Checked>0 && Invalid==0);
    }
#endif
    auto* Door=FindObjectFast<UProceduralMeshComponent>(Ship,TEXT("PortHatch"));
    auto* Rung=FindObjectFast<UProceduralMeshComponent>(Ship,TEXT("Ladder_Port_3"));
    TArray<UStaticMeshComponent*> Wings;
    for(const TCHAR* Name:{TEXT("FlightPortUpper"),TEXT("FlightPortLower"),TEXT("FlightStarboardUpper"),TEXT("FlightStarboardLower")})
    {
        auto* Wing=FindObjectFast<UStaticMeshComponent>(Ship,FName(Name));
        if(!TestNotNull(Name,Wing))return false;
        Wings.Add(Wing);
    }
    if(!TestNotNull(TEXT("Inner leaf"),Door) || !TestNotNull(TEXT("Last tread"),Rung))return false;
    auto Key=[PC](FKey K,bool Down){PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));};
    auto After=[](float Sec,TFunction<void()> F){FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(F),Sec));};
    auto AssertWings=[=,this](double Span)
    {
        for(int I=0;I<Wings.Num();++I) TestTrue(*Wings[I]->GetName(),Wings[I]->GetRelativeTransform().Equals(SurveyVessel::WingPose(I,Span),.01));
    };
    const bool Evidence=FParse::Param(FCommandLine::Get(),TEXT("AirframeEvidence"));
    const FInspectionView Hero={TEXT("Folded"),{.75,-.48,.47},{-.37,.25,.896},4200.,.48};
    Pilot->ResetDeveloperPosition();
    FSurveyFlightFixture::AtSeat(Pilot);Key(EKeys::F,true);
    After(.2f,[=]{Key(EKeys::F,false);Key(EKeys::K,true);});
    After(.3f,[=]{Key(EKeys::K,false);AssertWings(0.);Key(EKeys::SpaceBar,true);});
    After(.45f,[=]{Key(EKeys::SpaceBar,false);Key(EKeys::H,true);});
    FSurveyFlightFixture::When(World,[=]{return Cover->GetRelativeLocation().X< -1.;},[=,this]{
        Key(EKeys::H,false);
        TestTrue(TEXT("Atmospheric flight releases outer shell first"),Cover->GetRelativeLocation().X< -1. && Door->GetRelativeLocation().IsNearlyZero());
        Pilot->SetActorLocation(FVector(.91,.28,-.3).GetSafeNormal()*174.e6);
    });
    After(2.4f,[=,this]{
        TestTrue(TEXT("Open port persists from atmosphere to orbit"),!Door->IsVisible() && Rung->IsVisible());
        Key(EKeys::H,true);
    });
    After(.2f,[=]{Key(EKeys::H,false);});
    FSurveyFlightFixture::When(World,[=]{return Door->IsVisible() && !Rung->IsVisible();},[=,this]{
        TestTrue(TEXT("Closing inner door precedes armour return"),Door->IsVisible() && Cover->GetRelativeLocation().X< -270. && !Rung->IsVisible());
    });
    auto Sealed=[=]{return Door->GetRelativeLocation().IsNearlyZero() && Cover->GetRelativeLocation().IsNearlyZero();};
    FSurveyFlightFixture::When(World,Sealed,[=,this]{
        TestTrue(TEXT("Both leaves reseal in space"),Sealed());
        if(Evidence) CaptureAirframe(*Ship,Hero,*this);
        Key(EKeys::K,true);
    });
    After(.25f,[=]{Key(EKeys::K,false);});
    After(2.f,[=,this]{
        AssertWings(1.);
        if(FParse::Param(FCommandLine::Get(),TEXT("VerifyCabinCheckpoint")))
        {
            TestTrue(TEXT("Save deployed orbital airframe"),Pilot->WriteCheckpoint());
            Pilot->ResetDeveloperPosition();
            TestTrue(TEXT("Restore deployed orbital airframe"),Pilot->ContinueCheckpoint() && Pilot->IsFlying());
            AssertWings(1.);
            TestTrue(TEXT("Restored armour latched"),Cover->GetRelativeLocation().IsNearlyZero());
        }
    });
    if(Evidence)
    {
        const FInspectionView Views[]={
            {TEXT("Top"),{0,0,1},{0,1,0},2837.38171,.214454809},
            {TEXT("Port"),{0,-1,0},{0,0,1},3717.00643,.409291174},
            {TEXT("Bow"),{1,0,0},{0,0,1},4114.86240,.563388698},
            {TEXT("Stern"),{-1,0,0},{0,0,1},2797.73455,.287384004},
            {TEXT("Belly"),{0,0,-1},{0,-1,0},16197.3121,.230925056},
            {TEXT("Extended"),{.508668,-.630280,.586519},{-.389034,.439461,.809646},4135.36,.353209}};
        for(auto V:Views)After(.15f,[=,this]{CaptureAirframe(*Ship,V,*this);});
    }
    After(.2f,[=]{Key(EKeys::K,true);Key(EKeys::H,true);Key(EKeys::LeftShift,true);Key(EKeys::W,true);});
    After(.2f,[=]{Key(EKeys::K,false);Key(EKeys::H,false);});
    After(2.3f,[=,this]{
        AssertWings(0.);TestTrue(TEXT("Hatch operates during Shift cruise"),!Door->IsVisible() && Rung->IsVisible());
        Key(EKeys::W,false);Key(EKeys::LeftShift,false);
        Pilot->ResetDeveloperPosition();
    });
    return true;
}
#endif
