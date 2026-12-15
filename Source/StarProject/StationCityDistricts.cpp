#include "StationCity.h"
#include "MeridianDistricts.h"
#include "SurveyOrbitalStation.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

void UStationCity::BuildDistricts(USceneComponent* Wheel)
{
    using namespace MeridianDistricts;
    UStaticMesh* Models[Count*2]={};
    for(int I=0;I<UE_ARRAY_COUNT(Models);++I) {
        const FString Path=FString::Printf(TEXT("/Game/Survey/OrbitalStation/City/Blocks/SM_%s%d"),Buildings[I/2].Asset,I%2);
        Models[I]=LoadObject<UStaticMesh>(nullptr,*Path);
    }
    TMap<int,UHierarchicalInstancedStaticMeshComponent*> Batches;
    ForEachPlot([&](int Stop,int Bay,int Half,int Band,const FLot& Plot,const FTransform& Lot) {
        auto* Mesh=Models[Plot.Model()];
        if(!Mesh)return;
        // Batch identical models locally. Keep a nearby origin for the
        // rotating instance buffer, especially at the two window galleries.
        const int Chunk=(Bay+22)/2;
        const int Key=(Stop*32+Chunk)*UE_ARRAY_COUNT(Models)+Plot.Model();
        auto*& Group=Batches.FindOrAdd(Key);
        if(!Group) {
            Group=NewObject<UHierarchicalInstancedStaticMeshComponent>(Station);
            Group->SetupAttachment(Wheel);
            Group->SetRelativeTransform(FTransform(Lot.GetRotation(),Lot.GetLocation()));
            Group->SetStaticMesh(Mesh);
            Group->SetMobility(EComponentMobility::Movable);Group->SetCanEverAffectNavigation(false);
            Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Group->SetCullDistances(52000,66000);Group->bAutoRebuildTreeOnInstanceChanges=false;
            Group->SetCastShadow(true);Districts.Add(Group);
        }
        if(Group->AddInstance(Lot.GetRelativeTransform(Group->GetRelativeTransform()))==INDEX_NONE)return;
        Parcels.Add({Mesh,Lot});
        const bool Window=Plot.Use>=Reading;
        const FVector Scale=Lot.GetScale3D();
        DistrictFootprint+=(Window?22.:36.)*46.*Scale.X*Scale.Y;
        auto Fixture=[&](FVector At,FVector Aim,EParcelLamp Type) {
            const auto Q=Lot.GetRotation()*FRotationMatrix::MakeFromXY(Aim,FVector::YAxisVector).ToQuat();
            const auto Location=Lot.TransformPosition(At*100.);
            LampCells.FindOrAdd(LampCell(Location*.01)).Add(DistrictLamps.Add({FTransform(Q,Location),Type}));
        };
        if(Window) {
            for(double Y:{-14.,12.})Fixture({-9.59,Y,2.01},{.72,0,-.69},EParcelLamp::Loggia);
        } else {
            // Match the two lines of recessed lighting below each room roof.
            if(Plot.Use!=Grove && Plot.Use!=Farm && Plot.Use!=Gym && Plot.Use!=Observatory) {
                const bool Utility=Plot.Use==Water || Plot.Use==Depot || Plot.Use==Workshop;
                const double Ceiling=Plot.Use==Water?7.58:Plot.Use==Archive || Plot.Use==Homes?5.97:
                    FMath::Min(Plot.Height()-1.43,Utility?6.63:4.66);
                for(double Sign:{-1.,1.})for(double Y:{-17.395,0.,17.395})for(double X:{4.90,11.88}) {
                    const double Z=Ceiling-(Y!=0. && Plot.Variant && Plot.Use!=Water?.34:0.);
                    Fixture({Sign*X,Y,Z-.32},-FVector::ZAxisVector,EParcelLamp::Room);
                }
            }
            for(double Y:{-13.,13.})Fixture({0,Y,Plot.Height()-.67},-FVector::ZAxisVector,EParcelLamp::Street);
            for(double Side:{-1.,1.})for(double Y:{-10.8,10.8})
                Fixture({Side*16.36,Y,2.55},{Side*.08,0,-1.},EParcelLamp::Entrance);
        }
    });
    for(auto& G:Districts){G->RegisterComponent();G->BuildTreeIfOutdated(false,true);}
}

void UStationCity::StreamBuildings()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    const APawn* Pilot=PC?PC->GetPawn():nullptr;
    if(!Pilot)return;
    // Use the actual pedestrian, including an immediate teleport or restore.
    // Retire dormant colliders without transporting a thousand multi-shape
    // kinematic bodies around the spindle on every physics tick.
    FVector P=Station->WheelFrame().InverseTransformPosition(Pilot->GetActorLocation());
    if(FMath::Abs(P.X)>17000. || FMath::Abs(FVector2D(P.Y,P.Z).Size()-MeridianHabitat::FloorRadius*100.)>9700.)
        P=FVector::ZeroVector;
    if((P-LastPedestrian).SizeSquared()<FMath::Square(180.))return;
    LastPedestrian=P;
    TArray<int,TInlineAllocator<24>> Wanted;
    for(int I=0;I<Parcels.Num();++I)if((Parcels[I].Pose.GetLocation()-P).SizeSquared()<FMath::Square(5800.))
        Wanted.Add(I);
    for(int I=0;I<SolidParcels.Num();++I)if(SolidParcels[I]!=INDEX_NONE && !Wanted.Contains(SolidParcels[I])){
        NearBuildings[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);SolidParcels[I]=INDEX_NONE;
    }
    for(int I:Wanted)if(!SolidParcels.Contains(I)) {
        int Slot=SolidParcels.Find(INDEX_NONE);
        if(Slot==INDEX_NONE) {
            auto* C=NewObject<UStaticMeshComponent>(Station);C->SetupAttachment(Station->ResidenceParent(1));
            C->SetMobility(EComponentMobility::Movable);C->SetVisibility(false);C->SetCastShadow(false);
            C->SetCanEverAffectNavigation(false);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCollisionResponseToAllChannels(ECR_Block);C->RegisterComponent();
            Slot=NearBuildings.Add(C);SolidParcels.Add(INDEX_NONE);
        }
        auto* C=NearBuildings[Slot].Get();C->SetStaticMesh(Parcels[I].Mesh);C->SetRelativeTransform(Parcels[I].Pose);
        C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);SolidParcels[Slot]=I;
    }
}
