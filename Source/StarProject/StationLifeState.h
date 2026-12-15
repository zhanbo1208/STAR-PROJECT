#pragma once
#include "CoreMinimal.h"
#include "StationLifeState.generated.h"

UENUM()
enum class EStationTray : uint8 { None, Clean, Served, Used };

USTRUCT()
struct FStationCycle
{
    GENERATED_BODY()
    UPROPERTY() float Seconds=0.f;
    UPROPERTY() bool Paused=false;
    UPROPERTY() uint8 Sample=0;
};

USTRUCT()
struct FStationLifeState
{
    GENERATED_BODY()
    UPROPERTY() TMap<FName,bool> Settings;
    UPROPERTY() TMap<FName,FStationCycle> Cycles;
    UPROPERTY() int32 SpareSeals=0;
    UPROPERTY() int32 FittedSeals=0;
    UPROPERTY() int32 ClaimedCases=0;
    UPROPERTY() TSet<FName> EmptyBelts;
    UPROPERTY() int32 WaterLitres=0;
    UPROPERTY() int32 Reports=0;
    UPROPERTY() FName LastReport;
    UPROPERTY() EStationTray Tray=EStationTray::None;
    UPROPERTY() FName TraySource;
    UPROPERTY() FName Seat;
    UPROPERTY() FName FilterLocation;
    UPROPERTY() FName Shower;
    UPROPERTY() bool HandsClean=false;
    UPROPERTY() bool CleanLinen=false;
    UPROPERTY() double ClockSeconds=12.*3600.;
    UPROPERTY() double WaterUntil=0.;
};
