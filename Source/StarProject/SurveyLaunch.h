#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurveyLaunch.generated.h"

class ASurveyPawn;
class UBoxComponent;
class UCanvasRenderTarget2D;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UStaticMeshComponent;

// The Meridian launch uses the same flight frame as the original vessel.
// All part pivots, contact geometry and instrument readings are hull-relative.
UCLASS()
class ASurveyLaunch : public AActor
{
    GENERATED_BODY()
public:
    ASurveyLaunch();
    void Assemble();
    void SetGear(double Stow);
    void SetAccess(double Travel, bool Docked);
    void UpdateInstruments(const ASurveyPawn& Pilot, const APlayerController& PC, float Dt);
    double SupportHeight(FVector LocalUp) const;
    static FVector Foot(int Index);

private:
    // Components are owned by the actor. Only the moving parts need handles.
    UStaticMeshComponent* Part(const FString& Name, const FString& Asset, USceneComponent* Parent,
        const FString& Shadow = FString());
    void BuildContacts(UStaticMesh* Hull);
    UStaticMeshComponent* Legs[4]{};
    UStaticMeshComponent* Shoes[4]{};
    UStaticMeshComponent* Pads[4]{};
    UStaticMeshComponent* Doors[20]{};
    UStaticMeshComponent* StairHead = nullptr;
    UStaticMeshComponent* StairFoot = nullptr;
    UStaticMeshComponent* UpperRail = nullptr;
    UStaticMeshComponent* LowerRail = nullptr;
    UStaticMeshComponent* StairDoor = nullptr;
    UStaticMeshComponent* CrewHatch = nullptr;
    UStaticMeshComponent* CrewHandle = nullptr;
    UStaticMeshComponent* Controls[5]{};
    UStaticMeshComponent* Jets[6]{};
    UMaterialInstanceDynamic* Glow[2]{};
    TArray<UBoxComponent*> Treads;
    TArray<class UPointLightComponent*> ApronLights;
    UProceduralMeshComponent* Feet = nullptr;
    UBoxComponent* Seal = nullptr;
    TArray<FVector> HullPoints;
    double Gear = 1., Stair = 0., Exhaust = 0., LiftExhaust = 0.;

    void InstallDeck(UStaticMeshComponent* Cabin);
    UFUNCTION() void DrawDeck(UCanvas* Canvas, int32 Width, int32 Height);
    UPROPERTY(Transient) TObjectPtr<UCanvasRenderTarget2D> Atlas;
    double NextPaint = 0.;
    struct FReadings
    {
        double Main=0., Lift=0., Gear=1., Stair=0., Heading=0., Bearing=0., RangeKm=0.;
        double Speed=0., Climb=0., Clearance=0., Bank=0., Pitch=0., AirKPa=0., CabinKPa=0.;
        FString Status, Target;
    } Data;
};
