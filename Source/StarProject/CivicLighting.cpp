#include "SurveyPort.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
FIntVector LightCell(FVector P)
{
    return {FMath::FloorToInt32(P.X/36.),FMath::FloorToInt32(P.Y/36.),FMath::FloorToInt32(P.Z/12.)};
}
}

void ASurveyPort::IndexCivicLights()
{
    CivicLightCells.Reset();
    for(int I=0;I<CivicLamps.Num();++I)CivicLightCells.FindOrAdd(LightCell(CivicLamps[I].Local)).Add(I);
    if(GetNetMode()==NM_DedicatedServer)return;
    constexpr int Capacity=10;
    ActiveCivicLamps.Init(INDEX_NONE,Capacity);
    for(int I=0;I<Capacity;++I){
        auto* Light=NewObject<USpotLightComponent>(this);
        Light->ComponentTags.Add(TEXT("CivicInteriorLight"));
        Light->SetupAttachment(RootComponent);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeRotation(FRotator(-90,0,0));
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetInnerConeAngle(53.f);
        Light->SetOuterConeAngle(78.f);
        Light->SetSourceRadius(16.f);
        Light->SetSpecularScale(.22f);
        Light->SetCastShadows(true);
        Light->SetVisibility(false);
        Light->RegisterComponent();
        CivicLightPool.Add(Light);
    }
    RefreshCivicLights();
}

void ASurveyPort::RefreshCivicLights()
{
    const auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->PlayerCameraManager || CivicLightPool.IsEmpty())return;
    const FVector Eye=GetActorTransform().InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation())*.01;
    const FIntVector Cell=LightCell(Eye);
    TArray<TPair<double,int>> Nearby;
    for(int X=-1;X<=1;++X)for(int Y=-1;Y<=1;++Y)for(int Z=-1;Z<=1;++Z){
        const auto* Members=CivicLightCells.Find(Cell+FIntVector(X,Y,Z));
        if(!Members)continue;
        for(int I:*Members){
            const auto& Lamp=CivicLamps[I];
            const double Elevation=Eye.Z-Lamp.Floor;
            if(Elevation<-.35 || Elevation>(Lamp.Home?5.8:12.))continue;
            const double D=FVector::DistSquared(Eye,Lamp.Local);
            if(D<36.*36.)Nearby.Emplace(D,I);
        }
    }
    Nearby.Sort([](const auto& A,const auto& B){return A.Key<B.Key || (A.Key==B.Key && A.Value<B.Value);});
    TArray<int,TInlineAllocator<10>> Wanted;
    for(int I=0;I<FMath::Min(Nearby.Num(),CivicLightPool.Num());++I)Wanted.Add(Nearby[I].Value);
    // Retain slots for fixtures that stay in view as their distance order changes.
    for(int& Active:ActiveCivicLamps)if(!Wanted.Contains(Active))Active=INDEX_NONE;
    for(int I:Wanted){
        if(ActiveCivicLamps.Contains(I))continue;
        const int Slot=ActiveCivicLamps.Find(INDEX_NONE);
        ActiveCivicLamps[Slot]=I;
        const auto& Lamp=CivicLamps[I];
        auto* Light=CivicLightPool[Slot].Get();
        Light->SetRelativeLocation(Lamp.Local*100.);
        Light->SetLightColor(Lamp.Warm?FLinearColor(1.f,.79f,.57f):FLinearColor(.73f,.90f,1.f));
        Light->SetIntensity(Lamp.Home?330.f:560.f);
        Light->SetAttenuationRadius(Lamp.Home?1530.f:2050.f);
    }
    for(int I=0;I<CivicLightPool.Num();++I)CivicLightPool[I]->SetVisibility(ActiveCivicLamps[I]!=INDEX_NONE);
}
