#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurveyCoordinates.h"
#include "SurveyOrbitSystem.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class ASurveyStar;
class ASurveyPlanet;

enum class EAtlasBody : uint8 { Planet, OrbitMark, Array };

struct FAtlasOrbit
{
    FString Id, Name, Parent;
    EAtlasBody Kind=EAtlasBody::Planet;
    int Number=0, Profile=0, Primary=INDEX_NONE;
    double RadiusKm=0., AxisKm=0., Eccentricity=0., EpochAnomaly=0., Rate=0.;
    FQuat Frame=FQuat::Identity;
    double EccentricAnomaly(double Seconds) const;
    FVector RelativeKm(double Seconds) const;
    FVector VelocityKmS(double Seconds) const;
};

UCLASS()
class ASurveyOrbitSystem : public AActor
{
    GENERATED_BODY()
public:
    ASurveyOrbitSystem();
    bool LoadAtlas();
    virtual void Tick(float Dt) override;
    void SetSeconds(double Time);
    double Seconds() const { return Elapsed; }
    const TArray<FAtlasOrbit>& Orbits() const { return Bodies; }
    int Meridian() const { return Home; }
    int Find(const FString& Id) const;
    int NearestPlanet(FVector Point) const { return NearestPlanetAt(Point, Elapsed); }
    int NearestPlanetAt(FVector Point, double Time) const;
    FSurveyBodyFrame PlanetFrame(int Index, double Time) const;
    FVector Position(int Index,double Time) const;
    FVector PrimaryFix(int Index,double Time) const;
    FVector StarPosition(double Time) const;
    FVector North() const { return SystemFrame.GetAxisZ(); }
    double LocalLimitCm(int Planet) const;
    double HeightCm(FVector Point,int Planet) const;
    double LightAt(FVector Point) const;
    double VisiblePhotosphere(FVector Eye,FVector ToStar) const;
    const UProceduralMeshComponent* Globe(int Index) const;
    static constexpr double StarRadiusKm=81000.;
    static constexpr double ArrivalKm=300.;
    // Fixed-exposure scene calibration at the innermost orbit, then inverse-square falloff.
    static constexpr double ReferenceKm=2870000., ReferenceLight=13.5;
private:
    TArray<FAtlasOrbit> Bodies;
    TArray<double> MarkLimits;
    TArray<FVector> Centers;
    double CenterTime=-1.;
    int Home=INDEX_NONE;
    double Elapsed=0.;
    FQuat SystemFrame=FQuat::Identity;
    UPROPERTY() TObjectPtr<UMaterialInterface> Geology;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Globes;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Surfaces;
    UPROPERTY() TObjectPtr<ASurveyStar> Star;
    UPROPERTY() TObjectPtr<ASurveyPlanet> MeridianTerrain;
    void BuildGlobe(int Index);
    void UpdateScene();
};
