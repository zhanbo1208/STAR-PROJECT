// Check the final packed tangent basis rather than the FBX import dialog alone.
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "HAL/IConsoleManager.h"

namespace
{
void SurveyFieldworkBasis(const TArray<FString>& Args)
{
    for(const FString& Path : Args)
    {
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Mesh){ UE_LOG(LogTemp,Error,TEXT("Basis missing mesh %s"),*Path);continue; }
        FAssetCompilingManager::Get().FinishAllCompilation();
        const FStaticMeshRenderData* Data=Mesh->GetRenderData();
        if(!Data){UE_LOG(LogTemp,Error,TEXT("Basis missing render buffers %s"),*Path);continue;}
        for(int32 LOD=0;LOD<Data->LODResources.Num();++LOD)
        {
            const FStaticMeshLODResources& Model=Data->LODResources[LOD];
            const auto& Buffer=Model.VertexBuffers.StaticMeshVertexBuffer;
            const auto& Points=Model.VertexBuffers.PositionVertexBuffer;
            const auto& Colours=Model.VertexBuffers.ColorVertexBuffer;
            const FIndexArrayView Indices=Model.IndexBuffer.GetArrayView();
            if(!Buffer.GetTangentData() || !Points.GetVertexData() || Indices.Num()==0)
            {
                UE_LOG(LogTemp,Error,TEXT("Basis buffers unavailable %s %d"),*Path,LOD);
                continue;
            }
            const uint32 Count=Buffer.GetNumVertices();
            if(Count!=Points.GetNumVertices()){ UE_LOG(LogTemp,Error,TEXT("Basis point count mismatch %s"),*Path);continue; }
            TBitArray<> Visited(false,Count);
            int32 Broken=0,Total=0,Skew=0;
            for(const FStaticMeshSection& Part : Model.Sections)
            {
                const FStaticMaterial& Slot=Mesh->GetStaticMaterials()[Part.MaterialIndex];
                const FString Name=Slot.ImportedMaterialSlotName.ToString();
                int32 Bad=0,Off=0,N=0;
                int32 C[5]={};
                FVector3f Example=FVector3f::ZeroVector,U=Example,V=Example,W=Example;
                for(uint32 I=Part.FirstIndex;I<Part.FirstIndex+3*Part.NumTriangles;++I)
                {
                    const uint32 Id=Indices[I];
                    if(Id>=Count || Visited[Id]) continue;
                    Visited[Id]=true;
                    const FVector3f T(Buffer.VertexTangentX(Id));
                    const FVector3f B=Buffer.VertexTangentY(Id);
                    const FVector3f A(Buffer.VertexTangentZ(Id));
                    const float D=FVector3f::DotProduct(FVector3f::CrossProduct(T,B),A);
                    if(!FMath::IsFinite(D) || FMath::Abs(D)<.1f)
                    {
                        ++Bad;
                        if(Bad==1){Example=Points.VertexPosition(Id);U=T;V=B;W=A;}
                    }
                    if(FMath::Abs(FVector3f::DotProduct(T,A))>.03f)++Off;
                    if(Colours.GetVertexData() && Id<Colours.GetNumVertices())
                    {
                        const int32 Alpha=Colours.VertexColor(Id).A;
                        ++C[Alpha%85==0?Alpha/85:4];
                    }
                    ++N;
                }
                Total+=N;Broken+=Bad;Skew+=Off;
                if(Bad>0 || Off>0 || Name==TEXT("M_LaunchWingSkin"))
                {
                    UE_LOG(LogTemp,Display,TEXT("Basis section %s %d %s counted %d invalid %d skew %d alpha %d/%d/%d/%d/%d example %s T %s B %s N %s"),
                        *Mesh->GetName(),LOD,*Name,N,Bad,Off,C[0],C[1],C[2],C[3],C[4],
                        *Example.ToString(),*U.ToString(),*V.ToString(),*W.ToString());
                }
            }
            UE_LOG(LogTemp,Display,TEXT("Basis result %s LOD%d vertices %u used %d faces %d invalid %d skew %d"),
                   *Mesh->GetName(),LOD,Count,Total,Indices.Num()/3,Broken,Skew);
        }
    }
}
static FAutoConsoleCommand SurveyFieldworkBasisCommand(
    TEXT("survey.FieldworkBasis"),TEXT("Measure packed tangent frames, UV sheet codes and reduced sections for survey meshes"),
    FConsoleCommandWithArgsDelegate::CreateStatic(&SurveyFieldworkBasis));
}
#endif
