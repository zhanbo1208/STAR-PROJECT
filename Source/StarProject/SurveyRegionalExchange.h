#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

// Allocation-free, opt-in kg exchange between arbitrary local faces and parent
// weather columns. Supply disjoint input, result and scratch buffers. The caller
// commits staged local stocks and successful parent results together per tick.
namespace SurveyRegionalExchange
{
struct FCell
{
    double ColumnKgM2, AreaM2, RemainderKg;
};

struct FFace
{
    std::uint32_t DomainId, FaceId, CellIndex;
    double DemandKg;
};

struct FFlux
{
    double ImportedKg, ExportedKg;
};

struct FCellResult
{
    double ColumnKgM2, RemainderKg, ImportedKg, ExportedKg;
};

struct FSum
{
    double Total = 0., Error = 0.;
    void Add(double Value)
    {
        const double Next = Total + Value;
        Error += std::abs(Total) >= std::abs(Value) ? (Total-Next)+Value : (Value-Next)+Total;
        Total = Next;
    }
    double Value() const { return Total + Error; }
};

struct FCellScratch
{
    FSum Demand, Imports, Exports;
    double RemainingKg = 0.;
    FCellResult Candidate{};
};

inline bool Nonnegative(double V) { return std::isfinite(V) && V>=0.; }

inline bool Prepare(std::span<const FCell> Cells, std::span<const FFace> Faces,
                    std::span<FCellScratch> Scratch)
{
    if (Cells.size()!=Scratch.size()) return false;
    for (std::size_t I=0; I<Cells.size(); ++I)
    {
        const auto& C=Cells[I];
        if (!Nonnegative(C.ColumnKgM2) || !std::isfinite(C.AreaM2) || C.AreaM2<=0. ||
            !std::isfinite(C.RemainderKg)) return false;
        const double Stock=C.ColumnKgM2*C.AreaM2 + C.RemainderKg;
        if (!Nonnegative(Stock)) return false;
        Scratch[I]={};
        Scratch[I].RemainingKg=Stock;
    }
    for (std::size_t I=0; I<Faces.size(); ++I)
    {
        const auto& F=Faces[I];
        if (F.CellIndex>=Cells.size() || !Nonnegative(F.DemandKg)) return false;
        if (I)
        {
            const auto& Prev=Faces[I-1];
            if (F.DomainId<Prev.DomainId || (F.DomainId==Prev.DomainId && F.FaceId<=Prev.FaceId)) return false;
        }
        auto& Work=Scratch[F.CellIndex];
        Work.Demand.Add(F.DemandKg);
        if (!Nonnegative(Work.Demand.Value())) return false;
    }
    return true;
}

// Faces are ordered by stable (domain, face) IDs. A pure outlet has zero demand.
inline bool Reserve(std::span<const FCell> Cells, std::span<const FFace> Faces,
                    std::span<FCellScratch> Scratch, std::span<double> Grants)
{
    if (Faces.size()!=Grants.size() || !Prepare(Cells,Faces,Scratch)) return false;
    for (std::size_t I=0; I<Faces.size(); ++I)
    {
        const auto& F=Faces[I];
        auto& Work=Scratch[F.CellIndex];
        const auto& C=Cells[F.CellIndex];
        const double Stock=C.ColumnKgM2*C.AreaM2 + C.RemainderKg;
        const double Demand=Work.Demand.Value();
        const double Scale=Demand>Stock ? Stock/Demand : 1.;
        double Grant=std::min(Work.RemainingKg,F.DemandKg*Scale);
        FSum Used=Work.Imports;
        Used.Add(Grant);
        if (Used.Value()>Stock)
        {
            // Round the face share down before it can promise more than the cell owns.
            Grant=std::max(0.,Grant-(Used.Value()-Stock));
            if (Grant>0.) Grant=std::nextafter(Grant,0.);
            Used=Work.Imports;
            Used.Add(Grant);
        }
        Work.Imports=Used;
        Grants[I]=Grant;
        Work.RemainingKg=std::max(0.,Stock-Used.Value());
    }
    return true;
}

// Compute all new parent states from fulfilled face exchanges. Outputs stay
// unchanged on rejection. Scratch has no persistence or external ownership.
inline bool Book(std::span<const FCell> Cells, std::span<const FFace> Faces,
                 std::span<const double> Grants, std::span<const FFlux> Actual,
                 std::span<FCellScratch> Scratch, std::span<FCellResult> Results)
{
    if (Cells.size()!=Results.size() || Faces.size()!=Grants.size() || Faces.size()!=Actual.size() ||
        !Prepare(Cells,Faces,Scratch)) return false;
    for (std::size_t I=0; I<Faces.size(); ++I)
    {
        auto& Work=Scratch[Faces[I].CellIndex];
        const auto& Flux=Actual[I];
        if (!Nonnegative(Grants[I]) || Grants[I]>Faces[I].DemandKg || !Nonnegative(Flux.ImportedKg) ||
            !Nonnegative(Flux.ExportedKg) || Flux.ImportedKg>Grants[I]) return false;
        Work.Imports.Add(Flux.ImportedKg);
        Work.Exports.Add(Flux.ExportedKg);
    }
    for (std::size_t I=0; I<Cells.size(); ++I)
    {
        auto& Work=Scratch[I];
        const auto& C=Cells[I];
        const double Imports=Work.Imports.Value(), Exports=Work.Exports.Value();
        if (!Nonnegative(Imports) || !Nonnegative(Exports) || Imports>Work.RemainingKg) return false;
        FSum Delta;
        Delta.Add(Exports);
        Delta.Add(-Imports);
        Delta.Add(C.RemainderKg);
        const double Target=Delta.Value();
        const double Column=std::max(0.,C.ColumnKgM2+Target/C.AreaM2);
        const double Carry=Target-(Column-C.ColumnKgM2)*C.AreaM2;
        if (!Nonnegative(Column) || !std::isfinite(Carry)) return false;
        Work.Candidate={Column,Carry,Imports,Exports};
    }
    for (std::size_t I=0; I<Cells.size(); ++I) Results[I]=Scratch[I].Candidate;
    return true;
}
}
