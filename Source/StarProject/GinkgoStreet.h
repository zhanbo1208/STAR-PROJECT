#pragma once

#include "MeridianHabitat.h"

// West window edge of A22. Local X points inland and Y follows the rotation.
// The 58.8 m landing chord clears the highest existing plate by 2.8 cm.
namespace GinkgoStreet
{
    constexpr double Bearing=1.4, Plinth=.266, Pitch=8.4, Rise=3.45, Front=13., Bridge=21.;
    constexpr double ServiceDrop=4.2;
    constexpr int Stops=5, BayStep=5;
    constexpr double AngleStep=3.*BayStep, TrackRadius=MeridianHabitat::FloorRadius+ServiceDrop-Plinth;
    constexpr double WestStair=4.8;
    inline double Angle(int Stop) {return Bearing+Stop*AngleStep;}
    inline bool StationBay(int Bay) {return Bay>0 && Bay%BayStep==0 && Bay/BayStep<Stops;}
    inline const TCHAR* StopName(int Stop) {
        static const TCHAR* const Names[]={TEXT("GINKGO"),TEXT("TRANSIT"),TEXT("ORCHARD"),TEXT("TIDAL"),TEXT("STILLWATER")};
        static_assert(UE_ARRAY_COUNT(Names)==Stops);
        return Names[Stop];
    }
    // Shared with Tools/StationCity/GinkgoLayout.py. Lengths in deck metres.
    constexpr double LocalRailX=17.49, FirstCarY=-5.65, SecondCarY=12.51;
    constexpr double DoorOffset=3.93, DoorHalf=1.02, LocalFloor=.186;
    constexpr double SillStart=15.20, SillEnd=LocalRailX-1.605, SillHeight=LocalFloor+.004;
    constexpr double CommonsX=11.60, ClearWidth=4.4, ClearLength=5.0;
    constexpr double RailEndY=-15.24, CrossingY=-18.39;
    // Transfer gallery. Eight identical bays start at the inside deck edge.
    constexpr int LinkBays=8;
    constexpr double LinkStart=23.28, BayLength=23.39, LinkHalf=1.60;
    constexpr double LinkEnd=LinkStart+LinkBays*BayLength;
    constexpr double CommonsY=FirstCarY-DoorOffset;
    // This smaller landing uses the Crossline A tangent, not the A22 street frame.
    constexpr double GardenX=102.3, GardenWidth=3.3, GardenLength=4.4;
    inline FVector LocalCarEye() {return {LocalRailX,CommonsY,MeridianHabitat::EyeM+LocalFloor-ServiceDrop+.035};}
    constexpr double StairX0=14.80, StairX1=21.52, StairY0=-26.4, StairY1=-24.;
    inline FTransform Frame(int Stop=0) {
        return FTransform(FVector(0,0,Plinth*100.))*MeridianHabitat::DeckFrame(-MeridianHabitat::WindowX,Angle(Stop));
    }
    inline FTransform LowerFrame() {return FTransform(FVector(0.,0.,-100.*ServiceDrop))*Frame();}
    inline FVector Eye() {return {6.90,-Bridge,MeridianHabitat::EyeM+.075};}
    inline FVector Look() {return FVector(.076,1.,.132).GetSafeNormal();}
    inline FName Key(int Floor,int Bay,const TCHAR* Item) {
        return *FString::Printf(TEXT("GINKGO/%d%02d/%s"),Floor+1,Bay<0?Bay+4:Bay+3,Item);
    }
}

