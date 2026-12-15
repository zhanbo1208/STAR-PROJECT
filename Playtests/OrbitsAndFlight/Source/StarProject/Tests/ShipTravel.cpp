#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyShip.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShipTravel,"StarProject.Flight.UndercarriageTravel",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FShipTravel::RunTest(const FString&)
{
    auto* World=GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
    if(!TestNotNull(TEXT("Native flight world"),World))return false;
    TActorIterator<ASurveyShip> It(World);
    if(!It)return false;
    auto* Ship=*It;
    auto& Rig=Ship->Hardware;
    const double Gear=Rig.Gear,Stair=Rig.Stair;
    const bool Down=Rig.bGearDown;
    TArray<UStaticMeshComponent*> Parts;
    for(const TCHAR* Name:{TEXT("NosePort"),TEXT("NoseStarboard"),TEXT("AftPort"),TEXT("AftStarboard")})
        for(const TCHAR* Part:{TEXT("Leg"),TEXT("Shoe"),TEXT("Pad")})
            Parts.Add(Cast<UStaticMeshComponent>(Ship->GetDefaultSubobjectByName(FName(*(FString(Name)+Part)))));
    for(const TCHAR* Name:{TEXT("UpperStair"),TEXT("LowerStair"),TEXT("UpperStairRail"),TEXT("LowerStairRail")})
        Parts.Add(Cast<UStaticMeshComponent>(Ship->GetDefaultSubobjectByName(Name)));
    for(auto* Part:Parts)if(!TestTrue(TEXT("Moving mesh is installed"),Part && Part->GetStaticMesh()))return false;
    TArray<UStaticMeshComponent*> Moving;
    FString Poses=TEXT("sample,name,mesh,shown,x,y,z,qx,qy,qz,qw,sx,sy,sz\n");
    const bool Measure=FParse::Param(FCommandLine::Get(),TEXT("MeasureMechanisms"));
    if(Measure)
    {
        Moving=Parts;
        for(int32 Leaf=4;Leaf<20;++Leaf)
        {
            const FString Name=FString::Printf(TEXT("GearBay%d"),Leaf);
            auto* Part=Cast<UStaticMeshComponent>(Ship->GetDefaultSubobjectByName(*Name));
            if(!TestTrue(Name,Part && Part->GetStaticMesh()))return false;
            Moving.Add(Part);
        }
        for(const TCHAR* Id:{TEXT("GearBay0"),TEXT("GearBay1"),TEXT("GearBay2"),TEXT("GearBay3"),
            TEXT("StairCassetteDoor"),TEXT("TelescopingStairCassette"),TEXT("PressureHatch"),TEXT("LatchSpindle"),TEXT("CrewStick"),
            TEXT("CrewThrottle"),TEXT("CrewLiftLever"),TEXT("CrewPedalR"),TEXT("CrewPedalL")})
        {
            auto* Part=Cast<UStaticMeshComponent>(Ship->GetDefaultSubobjectByName(FName(Id)));
            if(!TestTrue(Id,Part && Part->GetStaticMesh()))return false;
            Moving.Add(Part);
        }
    }
    const double Lift=Rig.LiftExhaust;
    TArray<FTransform> Stored;
    for(auto* Part:Moving)Stored.Add(Part->GetRelativeTransform());
    const FTransform Hull=Ship->GetActorTransform();
    FString Csv=TEXT("sample,component,x,y,z,qx,qy,qz,qw\n");
    for(int I=0;I<=200;++I)
    {
        const double Extension=1.-I/200.;
        Rig.Restore(Extension,Extension,true,false);
        for(auto* Part:Parts)
        {
            const FTransform Local=Part->GetComponentTransform().GetRelativeTransform(Hull);
            const FVector V=Local.GetLocation();const FQuat Q=Local.GetRotation();
            Csv+=FString::Printf(TEXT("%d,%s,%.6f,%.6f,%.6f,%.9f,%.9f,%.9f,%.9f\n"),I,*Part->GetStaticMesh()->GetName(),
                V.X,V.Y,V.Z,Q.X,Q.Y,Q.Z,Q.W);
        }
    }
    if(Measure)
    {
        // The steps fold before the landing gear does. Preserve the rotation
        // handedness of the mirrored well doors in the exported transforms.
        for(int32 I=0;I<=200;++I)
        {
            const double U=I/200.;
            Rig.Restore(FMath::Min(1.,2.-U*2.),FMath::Max(0.,1.-U*2.),U<.7,false);
            Rig.LiftExhaust=1.-U;
            Ship->SetHatch(1.-FMath::Min(1.,U*4.));
            Ship->SetPilotControls(U,2.*U-1.,FMath::Sin(UE_PI*U*4.),2.*U-1.,.1);
            for(auto* Part:Moving)
            {
                const FTransform W=Part->GetComponentTransform();
                const FVector V=Hull.InverseTransformPosition(W.GetTranslation());
                const FQuat Q=Hull.GetRotation().Inverse()*W.GetRotation();
                const FVector S=W.GetScale3D()/Hull.GetScale3D();
                Poses+=FString::Printf(TEXT("%d,%s,%s,%d,%.6f,%.6f,%.6f,%.9f,%.9f,%.9f,%.9f,%.4f,%.4f,%.4f\n"),
                    I,*Part->GetName(),*Part->GetStaticMesh()->GetName(),int32(Part->IsVisible()),
                    V.X,V.Y,V.Z,Q.X,Q.Y,Q.Z,Q.W,S.X,S.Y,S.Z);
            }
        }
        TestTrue(TEXT("Time-ordered phases and mirrored scales"),FFileHelper::SaveStringToFile(Poses,
            *(FPaths::ProjectSavedDir()/TEXT("MechanismTravel.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
        for(int32 I=0;I<Moving.Num();++I)Moving[I]->SetRelativeTransform(Stored[I]);
        Rig.LiftExhaust=Lift;
    }
    Rig.Restore(Gear,Stair,Down,false);
    const FString Path=FPaths::ProjectSavedDir()/TEXT("ShipTravel.csv");
    TestTrue(TEXT("Recorded 201 poses of all four legs, feet and boarding stair"),FFileHelper::SaveStringToFile(Csv,*Path));
    return true;
}
#endif
