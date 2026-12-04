#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../MeridianCommsArray.h"
#include "../SurveyMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMeridianCommsTest,"StarProject.Orbit.MeridianCommsArray",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FMeridianCommsTest::RunTest(const FString&)
{
    UWorld* W=GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    if(!TestNotNull(TEXT("Survey game world"),W))return false;
    TActorIterator<AMeridianCommsArray> It(W);
    if(!It){AddError(TEXT("No deployed L-44 communications array"));return false;}
    AMeridianCommsArray* Array=nullptr;
    for(;It;++It)if(It->Elements().Id==AMeridianCommsArray::AtlasId){
        TestNull(TEXT("One array for the Q3 orbit"),Array);Array=*It;
    }
    if(!TestNotNull(TEXT("Q3 L-44 is deployed"),Array))return false;
    auto* PC=W->GetFirstPlayerController();
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Survey pilot"),Pilot))return false;
    auto* Shell=CastChecked<UStaticMeshComponent>(Array->GetRootComponent());
    UStaticMesh* Mesh=Shell->GetStaticMesh();
    if(!TestNotNull(TEXT("Cooked L-44 static mesh"),Mesh))return false;
    const FVector Span=Mesh->GetBoundingBox().GetSize()*.01;
    TestTrue(TEXT("Blueprint envelope 1125 x 1125 x 1860 m"),Span.Equals({1125.,1125.,1860.},.02));
    TestEqual(TEXT("Hull, luminous border and field volume are present"),Mesh->GetStaticMaterials().Num(),3);
    for(int I=0;I<Shell->GetNumMaterials();++I)TestNotNull(TEXT("Assigned material"),Shell->GetMaterial(I));

    FString Text;
    TSharedPtr<FJsonObject> Chart;
    if(!FFileHelper::LoadFileToString(Text,*(FPaths::ProjectDir()/TEXT("StarChart/orbit editor/farstar-atlas.json"))) ||
       !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Chart))
    {AddError(TEXT("Missing project orbit chart"));return false;}
    const auto& Bodies=Chart->GetArrayField(TEXT("bodies"));
    const auto* Row=Bodies.FindByPredicate([](const auto& B){return B->AsObject()->GetStringField(TEXT("id"))==AMeridianCommsArray::AtlasId;});
    if(!TestNotNull(TEXT("Deployed array ID in orbit file"),Row))return false;
    const auto Body=(*Row)->AsObject();
    const double E=Body->GetNumberField(TEXT("e")),Nu=FMath::DegreesToRadians(Body->GetNumberField(TEXT("phase")));
    const double Angle=Nu+FMath::DegreesToRadians(Body->GetNumberField(TEXT("peri")));
    const double R=Body->GetNumberField(TEXT("a"))*(1.-E*E)/(1.+E*FMath::Cos(Nu));
    const FVector Epoch=Array->FrameAt(0.).GetLocation();
    double Inclination=0.,Node=0.;
    Body->TryGetNumberField(TEXT("inclination"),Inclination);
    Body->TryGetNumberField(TEXT("ascendingNode"),Node);
    const double I=FMath::DegreesToRadians(Inclination),O=FMath::DegreesToRadians(Node);
    const FVector NodeAxis(FMath::Cos(O),FMath::Sin(O),0.);
    const FVector Across(-FMath::Sin(O)*FMath::Cos(I),FMath::Cos(O)*FMath::Cos(I),FMath::Sin(I));
    const FVector Expected=(NodeAxis*FMath::Cos(Angle)+Across*FMath::Sin(Angle))*R*1.e5;
    TestTrue(TEXT("Epoch position uses chart radius, node, inclination and argument"),Epoch.Equals(Expected,.1));
    const FVector QuarterOrbit=Array->FrameAt(Array->PeriodSeconds()*.25).GetLocation();
    TestTrue(TEXT("Orbit stays in the chart plane"),FMath::Abs(QuarterOrbit.Dot(NodeAxis^Across))<.1);
    TestTrue(TEXT("Orbit closes after one period"),Epoch.Equals(Array->FrameAt(Array->PeriodSeconds()).GetLocation(),.1));
    TestTrue(TEXT("Beacon follows the mesh origin"),Pilot->BeaconPosition(Pilot->CommsBeacon).Equals(Array->GetActorLocation(),.01));
    const FTransform Frame=Array->GetActorTransform();
    auto Trace=[&](FVector A,FVector B){
        FHitResult Hit;
        return W->LineTraceSingleByChannel(Hit,Frame.TransformPosition(A*100.),Frame.TransformPosition(B*100.),
                                           ECC_GameTraceChannel1) && Hit.GetActor()==Array;
    };
    TestTrue(TEXT("Solid base blocks the vessel channel"),Trace({0,0,-1030},{0,0,-780}));
    TestFalse(TEXT("Blue projected ring is traversable"),Trace({480,0,300},{480,0,100}));
    AddInfo(FString::Printf(TEXT("L-44 %.1f x %.1f x %.1f m; %s; epoch %.4f km / %.2f deg; orbit %.2f min"),
        Span.X,Span.Y,Span.Z,AMeridianCommsArray::AtlasId,Epoch.Size()*1.e-5,FMath::RadiansToDegrees(Angle),Array->PeriodSeconds()/60.));

    FString ViewPath;
    const bool Capture=FParse::Value(FCommandLine::Get(),TEXT("CommsArrayView="),ViewPath) && !ViewPath.IsEmpty();
    auto* Camera=Capture?W->SpawnActor<ACameraActor>():nullptr;
    auto* Previous=PC->GetViewTarget();
    auto* HUD=PC->GetHUD();
    const bool ShowHUD=HUD && HUD->bShowHUD;
    if(Camera)
    {
        if(HUD)HUD->bShowHUD=false;
        Camera->AttachToActor(Array,FAttachmentTransformRules::KeepRelativeTransform);
        const FVector Eye(1.55e5,3.35e5,1.22e5);
        Camera->SetActorRelativeLocation(Eye);
        Camera->SetActorRelativeRotation((-Eye).Rotation());
        Camera->GetCameraComponent()->SetFieldOfView(62.f);
        PC->SetViewTarget(Camera);
    }
    auto After=[](float Seconds,TFunction<void()> Fn){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(Fn),Seconds));
    };
    After(1.2f,[=,this]{
        TestTrue(TEXT("Orbit advances in the running scene"),FVector::Dist(Frame.GetLocation(),Array->GetActorLocation())>100.);
        TestTrue(TEXT("Moving quantum target and physical mesh stay coincident"),
                 Pilot->BeaconPosition(Pilot->CommsBeacon).Equals(Array->GetActorLocation(),.01));
        if(Camera)FScreenshotRequest::RequestScreenshot(ViewPath,false,false);
    });
    if(Camera)After(.6f,[=]{PC->SetViewTarget(Previous);if(HUD)HUD->bShowHUD=ShowHUD;Camera->Destroy();});
    return true;
}
#endif
