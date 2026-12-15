#pragma once

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

// The one-section companion shares the render mesh's pivot and transforms.
// Only the opaque depth is submitted to the shadow pass. All other passes,
// interaction and visibility queries continue to use the original component.
namespace FieldworkDepth
{
inline void Configure(UPrimitiveComponent& Depth)
{
    Depth.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Depth.SetCanEverAffectNavigation(false);
    Depth.SetRenderInMainPass(false);
    Depth.SetRenderInDepthPass(false);
    Depth.SetVisibleInRayTracing(false);
    Depth.bVisibleInReflectionCaptures=false;
    Depth.bVisibleInRealTimeSkyCaptures=false;
    Depth.bUseAsOccluder=false;
    Depth.bAffectDistanceFieldLighting=false;
    Depth.bAffectDynamicIndirectLighting=false;
    Depth.SetCastShadow(true);
    Depth.ComponentTags.AddUnique(TEXT("OpaqueDepth"));
}

// Runtime fittings have no component template on a saved actor. Keep their
// depth component directly below the source so door travel and banking agree.
inline UStaticMeshComponent* Companion(UStaticMeshComponent* Surface,const TCHAR* Mesh)
{
    if(!Surface || !Surface->GetStaticMesh() || !Surface->CastShadow || !Mesh)return nullptr;
    AActor* Owner=Surface->GetOwner();
    const FString Path=FString(TEXT("/Game/Survey/Fieldwork/"))+Mesh;
    UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
    if(!Asset || !Owner)return nullptr;
    auto* Depth=NewObject<UStaticMeshComponent>(Owner);
    Depth->SetupAttachment(Surface);
    Depth->SetMobility(Surface->Mobility);
    Depth->SetStaticMesh(Asset);
    Depth->bCastShadowAsTwoSided=Surface->bCastShadowAsTwoSided;
    Depth->SetCullDistance(Surface->LDMaxDrawDistance);
    Configure(*Depth);
    Owner->AddInstanceComponent(Depth);
    Depth->RegisterComponent();
    if(Depth->IsRegistered())Surface->SetCastShadow(false);
    return Depth;
}
}
