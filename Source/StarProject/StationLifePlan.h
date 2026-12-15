#pragma once
#include "MeridianHabitat.h"

namespace StationLife
{
enum class EUse { Long, Short, Tea, Galley, Dining, Lounge, Fitness, Plant, Clinic, Stores };
enum class EAction { Locker, Drawer, Fold, Charge, Curtain, Reading, Rest, Door, Shower, Toilet, Hands,
    Laundry, Linen, Drink, Cold, Tray, Serve, Dine, Return, Clean, Sit, Exercise, Exam, Parcel, Stock, Filter, Recycle,
    Mineral, ToolBench, Fabricate, Analyse, Purify, Dispatch, Claim, FlatDoor };
enum class EShift { Breakfast, Lunch, Supper, Clearing, Cleaning, Standby, Quiet };
enum class EMotion { None, Toggle, Reading, Water, CarriedTray, Service, Enabled, Drive };
struct FBay
{
    int Stop, Index, Side;
    // B23E's exercise and shower suite occupies the inner court behind
    // Kiln's service rooms. Its window seats remain beside the pressure panes.
    double RoomAxis() const {return Stop==2 && Index==1 && Side==1?62.:MeridianHabitat::RoomX;}
    FTransform Frame() const;
    FString Address() const;
    EUse Use() const;
    bool Bunks() const;
    bool Dining() const;
    bool HasWC() const;
    int WindowSeats() const;
    FName Key(const TCHAR* Fitting,int Number=0) const;
};
const TCHAR* RoleName(EUse Use);
EShift ShiftAt(double Seconds);
const TCHAR* ShiftName(EShift Shift);
bool Serving(EShift Shift);
struct FDevice
{
    FName Id;
    int Zone;
    EAction Action;
    FVector Touch,Approach,Seated,Facing; // cm and unit direction in the fixed station or rotating wheel
    FName Parent;
    FName Machine=NAME_None; // common key for both ends of a conveyor
};
struct FProp
{
    FName Mesh,Control;
    int Zone;
    FTransform Closed,Open;
    EMotion Motion;
    bool Solid;
    float Range;
};
struct FSign
{
    int Zone;
    FTransform Pose;
    FString Text;
    float Size;
    FColor Ink;
    bool Clock;
    bool Integrated=false; // The supporting plate is part of the building mesh.
};
struct FLayout
{
    TArray<FDevice> Devices;
    int FirstCoachSeat=0;
    TArray<FDevice> CoachSeats; // original seat frames at L01
    TArray<FProp> Props;
    TArray<FSign> Signs;
    // Relative to the wheel, with a rigid (unscaled) moving assembly.
    TMap<FName,FTransform> Machines;
    void InstallMachines();
    void InstallStreet();
    TMap<FName,int> DeviceIndex;
    TMap<FIntVector,TArray<int>> DeviceCells,SignCells;
    void Build();
    const FDevice* Find(FName Id) const;
    static FIntVector Cell(FVector Cm);
};
}
