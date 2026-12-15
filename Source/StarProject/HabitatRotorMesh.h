#pragma once

#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "HabitatRotorMesh.generated.h"

UCLASS()
class UHabitatRotorMesh : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    FVector LocalViewAnchor = FVector::ZeroVector;
    virtual FMatrix GetRenderMatrix() const override;
};

// Imported fixtures must use the same rotating reference as the procedural
// deck. Collision and attachment transforms remain in their original space.
UCLASS()
class UHabitatLandmarkMesh : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    FVector LocalViewAnchor = FVector::ZeroVector;
    virtual FMatrix GetRenderMatrix() const override;
};
