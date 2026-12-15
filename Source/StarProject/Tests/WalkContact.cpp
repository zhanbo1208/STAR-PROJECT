#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../MeridianBerth.h"
#include "../SurveyMode.h"
#include "../SurveyOrbitalStation.h"
#include "../SurveyWalk.h"
#include "Components/BoxComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWalkContactTest,"StarProject.Interaction.WallAndRail",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FWalkContactTest::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestTrue(TEXT("Station and walking pawn"),P && P->OrbitalStation && P->Ship))return false;
    P->ResetDeveloperPosition();
    const auto Frame=P->OrbitalStation->GetActorTransform();
    const FVector Up=Frame.GetUnitAxis(EAxis::Z),Along=Frame.GetUnitAxis(EAxis::Y);
    for(int PortIndex=0;PortIndex<MeridianBerth::PortCount;++PortIndex)
    {
        const FVector Centre=Frame.TransformPosition(FVector(MeridianBerth::PortX(PortIndex),
            MeridianBerth::BayY(4),MeridianBerth::HubFloor+1.75)*100.);
        for(double Side:{-1.,1.})
        {
            const FVector Toward=Frame.GetUnitAxis(EAxis::X)*Side;
            const FString Name=FString::Printf(TEXT("Axial %d wall %.0f"),PortIndex+1,Side);
            P->TeleportDeveloper(Centre,Along);
            auto Walk=[&](FVector Intent,int Frames){
                for(int I=0;I<Frames;++I)P->MovePerson(Intent,false,1./60.,P->Ship->GetActorTransform());
                return P->GetActorLocation();
            };
            const FVector Contact=Walk({0,-Side,0},26);
            const double Clearance=(Contact-Centre).Dot(Toward);
            TestTrue(Name+TEXT(" stops the suit"),Clearance>60. && Clearance<148.);
            const FVector Slide=Walk({1,-Side,0},23);
            TestTrue(Name+TEXT(" slides while pushing into wall"),(Slide-Contact).Dot(Along)>85. &&
                (Slide-Centre).Dot(Toward)<148.);
            const FVector Away=Walk({0,Side,0},10);
            TestTrue(Name+TEXT(" release and step away"),(Slide-Away).Dot(Toward)>60.);
            TestTrue(Name+TEXT(" feet stay on deck"),FMath::Abs((Away-Centre).Dot(Up))<5.);
            AddInfo(FString::Printf(TEXT("%s along %.1f cm, away %.1f cm, height error %.2f cm"),*Name,
                (Slide-Contact).Dot(Along),(Slide-Away).Dot(Toward),(Away-Centre).Dot(Up)));
        }
    }
    P->ResetDeveloperPosition();

    // A sloped thin rail ending at a perpendicular wall, away from the live level.
    const FTransform Basis(Frame.GetRotation(),Frame.TransformPosition({0.,0.,380000.}));
    auto Block=[&](FVector Location,FVector HalfExtent,double Pitch){
        auto* Actor=World->SpawnActor<AActor>();
        auto* Box=NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(HalfExtent);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
        Box->SetWorldLocationAndRotation(Basis.TransformPosition(Location),Basis.GetRotation()*FRotator(Pitch,0,0).Quaternion());
        Box->RegisterComponent();
        return Actor;
    };
    auto* Rail=Block({0.,100.,-74.},{340.,4.,5.},10.);
    auto* Wall=Block({212.,0.,-65.},{6.,300.,130.},0.);
    auto Sweep=[&](FVector From,FVector Delta){
        return Basis.InverseTransformPosition(SurveyWalk::Sweep(*World,Basis.TransformPosition(From),
            Basis.TransformPosition(From+Delta),Up));
    };
    const FVector Edge=Sweep({0,0,0},{0,200,0});
    TestTrue(TEXT("Thin rail blocks crosswise motion"),Edge.Y>60. && Edge.Y<65.);
    const FVector Slide=Sweep(Edge,{120,60,0});
    TestTrue(TEXT("Push diagonally along rail without climbing"),Slide.X>115. && Slide.Y<65. && FMath::Abs(Slide.Z)<1.);
    const FVector Corner=Sweep(Slide,{130,60,0});
    TestTrue(TEXT("Second wall allows partial slide"),Corner.X>168. && Corner.X<175. && Corner.Y<65.);
    const FVector Escape=Sweep(Corner,{-55,-55,0});
    TestTrue(TEXT("Back out of corner"),Corner.X-Escape.X>50. && Corner.Y-Escape.Y>50.);
    const FVector Recover=Sweep({0.,67.,0.},{75.,0.,0.});
    TestTrue(TEXT("Recover a shallow overlap and continue in one stride"),Recover.X>72. && Recover.Y<65.);
    Rail->Destroy();
    Wall->Destroy();
    return true;
}
#endif
