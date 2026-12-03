// Host adapter and microbenchmark for the allocation-free game-source interface.
#include "SurveyRegionalExchange.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <vector>

using namespace SurveyRegionalExchange;
#if defined(_WIN32)
#define PROBE extern "C" __declspec(dllexport)
#else
#define PROBE extern "C" __attribute__((visibility("default")))
#endif

PROBE int plan_faces(const FCell* Cells,unsigned CellCount,const FFace* Faces,unsigned FaceCount,double* Grants)
{
    std::vector<FCellScratch> Scratch(CellCount);
    return Reserve({Cells,CellCount},{Faces,FaceCount},Scratch,{Grants,FaceCount});
}
PROBE int book_faces(const FCell* Cells,unsigned CellCount,const FFace* Faces,unsigned FaceCount,
    const double* Grants,const FFlux* Actual,FCellResult* Results)
{
    std::vector<FCellScratch> Scratch(CellCount);
    return Book({Cells,CellCount},{Faces,FaceCount},{Grants,FaceCount},{Actual,FaceCount},Scratch,{Results,CellCount});
}

PROBE int benchmark_faces(double* Values)
{
    constexpr int Count=32, NumFaces=128, Samples=121, Batch=64;
    std::array<FCell,Count> Cells;
    std::array<FFace,NumFaces> Faces;
    std::array<FFlux,NumFaces> Fluxes;
    std::array<FCellScratch,Count> Scratch;
    std::array<FCellResult,Count> Results;
    std::array<double,NumFaces> Grants;
    std::array<double,Samples> Timings;
    for (int C=0; C<Count; ++C) Cells[C]={.02,100.,0.};
    for (unsigned I=0; I<NumFaces; ++I) Faces[I]={I/4,I%4,I%Count,.75};
    double Guard=0.;
    for (int S=0; S<Samples; ++S)
    {
        const auto Begin=std::chrono::steady_clock::now();
        for (int J=0; J<Batch; ++J)
        {
            Faces[0].DemandKg=.75+.001*(J%9);
            if (!Reserve(Cells,Faces,Scratch,Grants)) return 0;
            for (int I=0; I<NumFaces; ++I) Fluxes[I]={.75*Grants[I],.01};
            if (!Book(Cells,Faces,Grants,Fluxes,Scratch,Results)) return 0;
            Guard+=Results[0].ColumnKgM2+Grants[0];
        }
        Timings[S]=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-Begin).count()/Batch;
    }
    if (!(Guard>0.)) return 0;
    std::sort(Timings.begin(),Timings.end());
    Values[0]=Timings[Samples/2]; Values[1]=Timings[114]; Values[2]=sizeof(Scratch);
    return 1;
}
