#pragma once

#include "CoreMinimal.h"
#include "MeridianHabitat.h"
#include "GinkgoStreet.h"

// See Docs/StationArchitecture.md. Each address spans two rows of four
// buildings, flanked by the two continuous, furnished window promenades.
namespace MeridianDistricts
{
enum EUse { Homes, Ward, Archive, Grove, Farm, Gym, Kitchen, Observatory, Workshop, Depot, Water, Assay,
    Reading, Arbor, Cafe, Lookout, Count };
struct FBuilding { const TCHAR* Asset; const TCHAR* Front; double Height; };
inline constexpr FBuilding Buildings[]={
    {TEXT("Homes"),TEXT("GARDEN FLATS"),11.6}, {TEXT("Ward"),TEXT("OUTPATIENTS"),7.8},
    {TEXT("Archive"),TEXT("LIBRARY"),10.4}, {TEXT("Grove"),TEXT("CANOPY WALK"),12.8},
    {TEXT("Farm"),TEXT("HYDROPONICS"),9.6}, {TEXT("Gym"),TEXT("RECREATION"),11.9},
    {TEXT("Kitchen"),TEXT("CANTEEN"),6.8}, {TEXT("Observatory"),TEXT("PLANETARIUM"),12.3},
    {TEXT("Workshop"),TEXT("FABRICATION"),10.9}, {TEXT("Depot"),TEXT("FREIGHT"),8.9},
    {TEXT("Water"),TEXT("WATER RECOVERY"),10.1}, {TEXT("Assay"),TEXT("MATERIALS LAB"),7.5},
    {TEXT("Reading"),TEXT("READING ROOM"),14.8}, {TEXT("Arbor"),TEXT("NURSERY"),15.3},
    {TEXT("Cafe"),TEXT("TEA DECK"),14.2}, {TEXT("Lookout"),TEXT("SKYWATCH"),15.8}
};
static_assert(UE_ARRAY_COUNT(Buildings)==Count);

struct FQuarter { int End; const TCHAR* Name; EUse Street[4], Window[2]; };
inline constexpr FQuarter Plan[2][9]={
    {
        {5,TEXT("SEEDBANK"),{Farm,Grove,Water,Ward},{Arbor,Reading}},
        {10,TEXT("WELLSPRING"),{Ward,Gym,Homes,Grove},{Lookout,Arbor}},
        {15,TEXT("LYCEUM"),{Archive,Observatory,Homes,Kitchen},{Reading,Cafe}},
        {20,TEXT("TERRACES"),{Homes,Kitchen,Grove,Gym},{Arbor,Lookout}},
        {24,TEXT("LANTERN"),{Grove,Homes,Archive,Ward},{Reading,Arbor}},
        {29,TEXT("TRANSIT"),{Observatory,Archive,Gym,Homes},{Lookout,Cafe}},
        {34,TEXT("ORCHARD"),{Kitchen,Farm,Grove,Homes},{Cafe,Arbor}},
        {39,TEXT("TIDAL"),{Water,Gym,Ward,Farm},{Arbor,Reading}},
        {43,TEXT("STILLWATER"),{Homes,Grove,Archive,Observatory},{Reading,Lookout}}
    },{
        {4,TEXT("BOND"),{Depot,Workshop,Water,Kitchen},{Cafe,Lookout}},
        {9,TEXT("FORGE"),{Workshop,Assay,Depot,Homes},{Reading,Cafe}},
        {14,TEXT("SURVEY"),{Observatory,Assay,Archive,Workshop},{Lookout,Reading}},
        {19,TEXT("COLDSTORE"),{Farm,Depot,Kitchen,Water},{Arbor,Cafe}},
        {24,TEXT("KILN"),{Kitchen,Assay,Workshop,Depot},{Cafe,Lookout}},
        {29,TEXT("SLIPWAY"),{Workshop,Water,Observatory,Depot},{Lookout,Reading}},
        {34,TEXT("RELIEF"),{Gym,Homes,Ward,Kitchen},{Reading,Arbor}},
        {39,TEXT("ASSAY"),{Assay,Depot,Archive,Ward},{Arbor,Lookout}},
        {43,TEXT("HAVEN"),{Grove,Kitchen,Homes,Gym},{Cafe,Arbor}}
    }
};

struct FLot {
    const TCHAR* Quarter;
    EUse Use;
    int Variant;
    bool Turn;
    int Model() const { return 2*Use+Variant; }
    double Height() const { return Buildings[Use].Height-Variant*1.15; }
};
inline TCHAR RowCode(int Bay,int Half) {
    // Endcaps share their neighboring postal address, but form a third row.
    return FMath::Abs(Bay)==22?'T':Half?'N':'S';
}
inline FLot Parcel(int Stop,int Bay,int Half,int Band) {
    const auto& Quarters=Plan[Stop-1];
    const int Address=FMath::Clamp(Bay+22,1,43);
    int Q=0;
    while(Address>Quarters[Q].End)++Q;
    const FQuarter& District=Quarters[Q];
    const bool Window=Band==0 || Band==5;
    // A staggered plan allows a full quartet in each row without placing
    // identical entrances opposite one another across the street.
    const int Row=(Bay+22)*2+Half;
    const int Shift=Row+(Row/4)*2+Q;
    const auto Use=Window?District.Window[Band==5]:District.Street[(Band-1+Shift)%4];
    const int Variant=Window?(Row+Stop+Band)%2:(Row+Row/4+Band/2+Stop)%2;
    return {District.Name,Use,Variant,Window?Band==0:((Row/2+Band+Q)%3==0)};
}

// The directories, mesh instances and physical luminaires use the very
// same parcel transform. The central eastern precincts have custom layouts.
template<class Visitor> void ForEachPlot(Visitor Visit) {
    using namespace MeridianHabitat;
    const FVector2D Strips[]={{-103.7,-81.1},{-79.6,-42.4},{-40.7,-2.5},{2.5,40.7},{42.4,79.6},{81.1,103.7}};
    for(int Stop:{1,2})for(int Bay=-22;Bay<=22;++Bay)for(int Half:{0,1}) {
        const double Centre=3.*Bay,CrossStreet=Bay==0?.245:.048;
        const double Left=Half?Centre+CrossStreet:FMath::Max(-HalfArc,Centre-1.5)+.048;
        const double Right=Half?FMath::Min(HalfArc,Centre+1.5)-.048:Centre-CrossStreet;
        if(Right<=Left)continue;
        const double Bearing=(Stop==1?0.:180.)+(Left+Right)*.5;
        const double Length=2.*FloorRadius*FMath::Sin(FMath::DegreesToRadians((Right-Left)*.5));
        for(int Band=0;Band<UE_ARRAY_COUNT(Strips);++Band) {
            // A22 north and A23 south share the new water street and its approaches.
            if(Stop==HabitatA && Band==0 &&
               (((Bay==0 || GinkgoStreet::StationBay(Bay)) && Half==1) || (Bay==1 && Half==0)))continue;
            if(Band>=4 && Bay>=0 && Bay<=(Stop==1?1:2))continue;
            const FLot Plot=Parcel(Stop,Bay,Half,Band);
            const auto S=Strips[Band];
            const FVector Scale((S.Y-S.X)/(Plot.Use>=Reading?22.:36.),Length/46.,1.);
            const FQuat Turn=Plot.Turn?FQuat(FVector::ZAxisVector,UE_DOUBLE_PI):FQuat::Identity;
            const auto Pose=FTransform(Turn,FVector(0,0,-3.),Scale)*DeckFrame((S.X+S.Y)*.5,Bearing);
            Visit(Stop,Bay,Half,Band,Plot,Pose);
        }
    }
}
}
