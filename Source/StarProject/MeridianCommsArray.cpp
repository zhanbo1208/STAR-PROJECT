#include "MeridianCommsArray.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AMeridianCommsArray::AMeridianCommsArray()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    Antenna=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("L44Antenna"));
    SetRootComponent(Antenna);
    Antenna->SetMobility(EComponentMobility::Movable);
    Antenna->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Antenna->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
}

void AMeridianCommsArray::Deploy(UWorld* World,const ASurveyOrbitSystem& System)
{
    UStaticMesh* Model=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Survey/CommsArray/SM_MeridianCommsArray.SM_MeridianCommsArray"));
    if(!Model)return;
    TMap<FString,AMeridianCommsArray*> Existing;
    for(TActorIterator<AMeridianCommsArray> It(World);It;++It)Existing.Add(It->Elements().Id,*It);
    for(const auto& Orbit:System.Orbits()){
        if(Orbit.Kind!=EAtlasBody::Array||Orbit.Primary!=System.Meridian())continue;
        auto* Array=Existing.FindRef(Orbit.Id);
        if(!Array)Array=World->SpawnActor<AMeridianCommsArray>();
        if(!Array)continue;
        Array->Orbit=Orbit;Array->Antenna->SetStaticMesh(Model);Array->SetOrbitSeconds(System.Seconds());
    }
}
FTransform AMeridianCommsArray::FrameAt(double Seconds) const
{
    const FVector P=Orbit.RelativeKm(Seconds)*1.e5,Up=P.GetSafeNormal();
    return FTransform(FRotationMatrix::MakeFromZX(Up,Up^Orbit.Frame.GetAxisZ()).ToQuat(),P);
}
void AMeridianCommsArray::SetOrbitSeconds(double Seconds)
{
    if(Orbit.Rate<=0.)return;
    Elapsed=Seconds;SetActorTransform(FrameAt(Elapsed));
}

void AMeridianCommsArray::Tick(float Dt)
{
    Super::Tick(Dt);
    SetOrbitSeconds(Elapsed+Dt);
}
