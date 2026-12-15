#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MeridianCity.h"
#include "GinkgoLine.h"
#include "StationCity.generated.h"

USTRUCT()
struct FStationPond
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> View;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Surface;
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Reflected;
    FVector Centre=FVector(690.,0.,-3.6);
    FVector2D HalfExtent=FVector2D(110.,2940.);
    double Last=-100.;
    FVector Eye=FVector::ZeroVector;
    FVector Forward=FVector::ZeroVector;
};

UCLASS()
class UStationCity : public UActorComponent
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    void BuildCity();
    void Advance(double Seconds);
    void SetViewAnchor(FVector WorldEye);
    FGinkgoLine WestLine;
    void RestoreLocal(int Stop,int Direction=1);
    FTransform LocalFrame() const {return LocalCars->GetComponentTransform();}
    void Call(int Stop);
    void Depart();
    FString CrosslineInfo(int Stop=0) const;
    double CrosslineSpeed() const;
    double LongitudinalAcceleration(bool West) const;
    int CrosslineSeconds() const;
    bool OpenAt(int Stop) const {return Phase==MeridianCity::ERailPhase::Open && At==Stop;}
    int Destination() const {return Phase==MeridianCity::ERailPhase::Running || Phase==MeridianCity::ERailPhase::Closing?3-At:At;}
    int At=1;
    double Fraction=0.,Opening=1.;
    MeridianCity::ERailPhase Phase=MeridianCity::ERailPhase::Open;
    FTransform TrainFrame() const;
    bool Ready() const {return Car!=nullptr;}
    void RestoreTrain(FName DestinationId);
    bool InspectAtlas(FVector WorldEye,FVector Look);
    int LiveAtlasBodies() const {return AtlasCount;}
    int LiveSignals() const {return SignalCount;}
    int ChartSelection() const {return SelectedBody;}
    double DistrictFootprint=0.;
    enum class EParcelLamp : uint8 { Street, Loggia, Entrance, Room };
    struct FParcelLamp {FTransform Pose;EParcelLamp Kind;};
    TArray<FParcelLamp> DistrictLamps;
    TMap<FIntVector,TArray<int>> LampCells;
    static FIntVector LampCell(FVector Metres) {return FIntVector(FMath::FloorToInt(Metres.X/52.),
        FMath::FloorToInt(Metres.Y/52.),FMath::FloorToInt(Metres.Z/52.));}
    UPROPERTY() TArray<TObjectPtr<class UHierarchicalInstancedStaticMeshComponent>> Districts;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Car;
    UPROPERTY() TObjectPtr<class ASurveyOrbitalStation> Station;
private:
    double Time=0.,Ride=0.;
    void AdvanceCrossline(double Seconds,bool Blocked);
    bool ReturnRequested=false;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Doors;
    UPROPERTY() TArray<TObjectPtr<class UHabitatRotorMesh>> DeckMeshes;
    UPROPERTY() TArray<TObjectPtr<class UHabitatLandmarkMesh>> Landmarks;
    UPROPERTY() TArray<TObjectPtr<class UTextRenderComponent>> PlatformStatus;
    UPROPERTY() TArray<TObjectPtr<class URectLightComponent>> ShopLights;
    UPROPERTY() TArray<TObjectPtr<class UAudioComponent>> Equipment;
    int PreviousShift=INDEX_NONE;
    void UpdateFacilities();
    UPROPERTY() TObjectPtr<USceneComponent> Chart;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Worlds;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Beacons;
    UPROPERTY() TObjectPtr<class UTextRenderComponent> ChartLegend;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Conics;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Guideway;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Hoist;
    double HoistTime=0.;
    UPROPERTY() TObjectPtr<class ASurveyOrbitSystem> System;
    double ChartDelay=0.;
    int AtlasCount=0,SignalCount=0,SelectedBody=0;
    void InstallAtlas(USceneComponent* Hall);
    void UpdateAtlas();
    void BuildDistricts(USceneComponent* Wheel);
    void BuildGinkgo(USceneComponent* Wheel);
    void UpdateGinkgo(FVector WorldEye);
    void BuildLocal(USceneComponent* Wheel);
    void AdvanceLocal(double Dt);
    void PlaceLocal();
    UPROPERTY() TObjectPtr<USceneComponent> LocalCars;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> LocalLeaves;
    UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> LocalBoards;
    UPROPERTY() TObjectPtr<UAudioComponent> LocalMotor;
    double LocalDisplay=-1.;
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> StreetBodies;
    UPROPERTY() TMap<FName,TObjectPtr<class UPointLightComponent>> BedsideLights;
    bool StreetCollides=false;
    UPROPERTY() FStationPond Canal;
    UPROPERTY() FStationPond Tidal;
    UPROPERTY() FStationPond Still;
    void SetupPond(FStationPond& Pond,UStaticMeshComponent* Mesh);
    void UpdateWaterView(FStationPond& Pond,const FTransform& Street,FVector LocalEye);
    void BuildPassengerHalls(USceneComponent* Wheel);
    void BuildPromenades(USceneComponent* Park,USceneComponent* Market);
    void BuildPlatformPlanting(USceneComponent* Base,int Stop);
    void BuildPlatformWing(USceneComponent* Parent,bool Garden);
    UStaticMeshComponent* Landmark(USceneComponent* Parent,const TCHAR* Name,FVector M=FVector::ZeroVector,double Yaw=0.,double Size=1.);
    void BuildPortHalls(USceneComponent* Hub,USceneComponent* Court,USceneComponent* Yard,USceneComponent* Ship);
    struct FParcel {UStaticMesh* Mesh;FTransform Pose;};
    TArray<FParcel> Parcels;
    TArray<int> SolidParcels;
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> NearBuildings;
    FVector LastPedestrian=FVector(DBL_MAX,0,0);
    void StreamBuildings();
    void PlaceDoors();
    void UpdateBoards();
    void InstallRailDisplays(USceneComponent* Parent, int CarNumber);
    UProceduralMeshComponent* Mount(MeridianCity::EModule Module,USceneComponent* Parent,const FTransform& Base);
};
