#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "SurveyFlightFixture.h"
#include "../SurveyTerrain.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFreeHatchTest,"StarProject.Flight.OpenHatchPassage",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FFreeHatchTest::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* Pilot=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Pilot"),Pilot)) return false;
    AActor* Ship=nullptr;
    for(TActorIterator<AActor> It(World);It;++It)
        if(FindObjectFast<UProceduralMeshComponent>(*It,TEXT("PortHatch"))){Ship=*It;break;}
    if(!TestNotNull(TEXT("Ship"),Ship)) return false;
    auto Key=[PC](FKey K,bool Down){
        if(PC->IsInputKeyDown(K)!=Down) PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));
    };
    auto After=[](float T,TFunction<void()> F){FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FDelayedFunctionLatentCommand>(MoveTemp(F),T));};
    auto Walk=[=,this](FKey K,TFunction<bool(FVector)> At){
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([=,this,Age=0.]() mutable {
            Age+=World->GetDeltaSeconds();
            const FVector Eye=Ship->GetActorTransform().InverseTransformPosition(Pilot->GetActorLocation());
            const bool Done=At(Eye);
            Key(K,!Done && Age<4.);
            if(!Done && Age>=4.) AddError(FString::Printf(TEXT("Passage stalled on %s at %s"),*K.GetFName().ToString(),*Eye.ToString()));
            return Done || Age>=4.;
        }));
    };
    for(int Leg=0;Leg<3;++Leg)
    {
        After(.05f,[=]{Pilot->ResetDeveloperPosition();FSurveyFlightFixture::AtSeat(Pilot);Key(EKeys::F,true);});
        After(.15f,[=]{
            Key(EKeys::F,false);
            const FVector Target=Pilot->BeaconPosition(ASurveyPawn::CityBeacon);
            const FVector Up=Target.GetSafeNormal();
            const FVector Pos=Up*(SurveyTerrain::MeanRadius+(Leg==0?2.e5:Leg==1?3.e7:1.1e7));
            FQuat Attitude=FRotationMatrix::MakeFromZX(Up,FVector::YAxisVector).ToQuat();
            if(Leg==1) Attitude*=FQuat(FVector::ForwardVector,1.3);
            if(Leg==2) Attitude=FRotationMatrix::MakeFromX(Target-Pos).ToQuat();
            Ship->SetActorLocationAndRotation(Pos,Attitude);
            Pilot->SetActorLocationAndRotation(Pos,Attitude);
            Key(EKeys::H,true);
            if(Leg==0){Key(EKeys::W,true);Key(EKeys::LeftShift,true);}
            if(Leg==2) Key(EKeys::B,true);
        });
        After(.15f,[=]{Key(EKeys::H,false);});
        if(Leg==2)
        {
            FSurveyFlightFixture::When(World,[=]{return Pilot->QuantumPhase()==EQuantumPhase::Ready;},[=,this]{
                Key(EKeys::B,false);TestTrue(TEXT("Live quantum ready"),Pilot->QuantumPhase()==EQuantumPhase::Ready);
                Key(EKeys::LeftMouseButton,true);
            },10.);
            FSurveyFlightFixture::When(World,[=]{return Pilot->QuantumPhase()==EQuantumPhase::Travelling;},[=,this]{
                Key(EKeys::LeftMouseButton,false);TestTrue(TEXT("Exit during actual transit"),Pilot->QuantumPhase()==EQuantumPhase::Travelling);
            },2.);
        }
        else After(2.25f,[]{});
        auto LeaveAt=MakeShared<FVector>();
        After(.08f,[=]{*LeaveAt=Ship->GetActorLocation();Key(EKeys::F,true);});
        After(.12f,[=,this]{
            Key(EKeys::F,false);Key(EKeys::W,false);Key(EKeys::LeftShift,false);
            TestTrue(TEXT("Free to stand while airborne"),Pilot->InCabin());
            if(Leg!=1) TestTrue(TEXT("Ship still moving after leaving helm"),FVector::Dist(*LeaveAt,Ship->GetActorLocation())>10.);
        });
        Walk(EKeys::S,[](FVector E){return E.X<232.;});
        Walk(EKeys::A,[=](FVector E){return !Pilot->InCabin() && E.Y< -327.;});
        After(.04f,[=,this]{
            TestTrue(TEXT("Walked fully outside without a boarding key"),!Pilot->InCabin() && !Pilot->IsFlying());
            if(Leg==2) TestTrue(TEXT("Quantum continues outside"),Pilot->QuantumPhase()==EQuantumPhase::Travelling);
            if(Leg==1) Key(EKeys::F,true);
        });
        if(Leg==1)
        {
            After(.15f,[=]{Key(EKeys::F,false);});
            After(2.3f,[=,this]{
                auto* Door=FindObjectFast<UProceduralMeshComponent>(Ship,TEXT("PortHatch"));
                TestTrue(TEXT("Can shut hatch from EVA"),Door->IsVisible());Key(EKeys::F,true);
            });
            After(.15f,[=]{Key(EKeys::F,false);});
            After(2.3f,[]{});
        }
        Walk(EKeys::D,[=](FVector E){return Pilot->InCabin() && E.Y> -32.;});
        Walk(EKeys::W,[](FVector E){return E.X>419.;});
        After(.08f,[=]{Key(EKeys::F,true);});
        After(.15f,[=,this]{
            Key(EKeys::F,false);TestTrue(TEXT("Returned through the same opening and took the controls"),Pilot->IsFlying());
            AddInfo(FString::Printf(TEXT("Completed actual out-and-back hatch passage, case %d (atmospheric cruise / rolled orbit / quantum)"),Leg));
        });
    }
    After(.1f,[=]{Pilot->ResetDeveloperPosition();});
    return true;
}
#endif
