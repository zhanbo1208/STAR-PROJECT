// Build from the repository root using a C++17 compiler. No Unreal libraries required.
#include "../../Source/StarProject/SurveyEnvironmentClock.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
using namespace SurveyEnvironment;
void Check(bool Value, const char* Description)
{
    if (!Value) { std::cerr << "FAIL " << Description << '\n'; std::exit(1); }
}
bool Near(double A, double B, double Tolerance = 1.e-9) { return std::abs(A - B) <= Tolerance; }

void TestFrameSchedule()
{
    std::vector<double> Reference;
    for (int Fps : {30, 60, 144})
    {
        FClock Clock;
        std::vector<double> Midpoints;
        for (int I=0; I<240*Fps; ++I)
            Clock.Advance(1./Fps, [&](double Dt, double T) {
                Check(Dt == 15., "fixed step unchanged at different frame rates");
                Midpoints.push_back(T);
            });
        Check(Clock.CompletedSteps() == 16 && Near(Clock.Seconds(), 240.), "boundary at 240 s");
        if (Reference.empty()) Reference = Midpoints;
        Check(Midpoints == Reference && Midpoints.front() == 7.5 && Midpoints.back() == 232.5,
            "identical forcing times across render rates");
    }
    FClock Clock;
    Check(Clock.SetRate(3600.), "3600x time accepted");
    int Calls=Clock.Advance(1., [](double,double){});
    Check(Calls==FClock::MaxStepsPerAdvance && Clock.PendingSeconds()==3480.,
        "acceleration limits work and retains all outstanding time");
    Check(Clock.Seconds()==135., "display time stays within one interval during catch-up");
    FClock Reloaded;
    Check(Reloaded.Restore(Clock.CompletedSteps(),Clock.PendingSeconds(),Clock.Rate()), "restore with debt");
    Check(Reloaded.SetRate(0.), "pause");
    Reloaded.Advance(300., [](double,double){Check(false,"paused clock stepped");});
    Check(Reloaded.PendingSeconds()==3480. && Reloaded.Seconds()==Clock.Seconds(), "paused debt and sun freeze");
    Check(Reloaded.SetRate(3600.), "resume");
    std::vector<double> OldTimes, NewTimes;
    while (Clock.PendingSeconds() >= FClock::StepSeconds)
    {
        Check(Clock.Advance(0., [&](double,double T){ OldTimes.push_back(T); })
            == Reloaded.Advance(0., [&](double,double T){ NewTimes.push_back(T); }), "identical catch-up");
    }
    Check(OldTimes==NewTimes && Clock.CompletedSteps()==240 && Clock.Seconds()==3600.,
        "restored catch-up produces the same ordered physical steps");
    Check(Clock.SetRate(1.) && !Clock.SetRate(-1.),"invalid rate rejected");
    Check(!Clock.SetRate(std::numeric_limits<double>::infinity()),"infinite rate rejected");
    Check(!Clock.Restore(-1,1.,1.) && !Clock.Restore(0,-1.,1.),"corrupt clock state rejected");
    Check(!Clock.Restore(FClock::MaxSteps,1.,1.) && !Clock.Restore(0,0.,3601.),"range checks");
    Clock.Advance(std::numeric_limits<double>::infinity(), [](double,double){Check(false,"infinite frame");});
    Clock.Advance(std::numeric_limits<double>::max(), [](double,double){Check(false,"oversize frame");});
    Clock.Advance(-20., [](double,double){Check(false,"negative frame");});
    Check(Clock.CompletedSteps()==240 && Clock.PendingSeconds()==0. && Clock.Rate()==1.,
        "invalid input is atomic");
    Check(Clock.Restore(FClock::MaxSteps-1,14.,1.),"long-running integer clock restore");
    Clock.Advance(1., [](double,double T){Check(T==FClock::MaxSeconds-7.5,"long epoch exact midpoint");});
    Check(Clock.CompletedSteps()==FClock::MaxSteps && Clock.Seconds()==FClock::MaxSeconds,"upper time bound");
}

void TestSolarGeometry()
{
    for (double Hours : {29.,19.,44.,33.})
    {
        const double Period=3600.*Hours;
        Check(RotationDegrees(0.,Hours)==0. && RotationDegrees(Period,Hours)==0., "rotation closure");
        Check(Near(RotationDegrees(Period*(100000.+.25),Hours),90.),"long-run quarter phase");
        Check(Near(RotationDegrees(-Period*.25,Hours),270.),"negative epoch");
    }
    const auto Noon=SolarAngles(1.,0.,0.,1.,0.,0.);
    const auto Sunrise=SolarAngles(1.,0.,0.,0.,1.,0.);
    const auto Sunset=SolarAngles(1.,0.,0.,0.,-1.,0.);
    const auto Midnight=SolarAngles(1.,0.,0.,-1.,0.,0.);
    Check(Noon.Valid && Noon.LocalHours==12. && Noon.ElevationDegrees==90. && !Noon.AzimuthDefined,
        "equatorial zenith");
    Check(Sunrise.LocalHours==6. && Sunrise.AzimuthDegrees==90. && Sunrise.ElevationDegrees==0.,
        "eastern horizon sunrise");
    Check(Sunset.LocalHours==18. && Sunset.AzimuthDegrees==270. && Sunset.ElevationDegrees==0.,
        "western horizon sunset");
    Check(Midnight.LocalHours==0. && Midnight.ElevationDegrees==-90., "equatorial midnight");
    const auto Pole=SolarAngles(0.,0.,2.,0.,0.,5.);
    Check(Pole.Valid && Pole.ElevationDegrees==90. && !Pole.LocalTimeDefined && !Pole.AzimuthDefined,
        "exact pole has elevation and no geographic meridian");
    const auto Northern=SolarAngles(1.,0.,1.,0.,0.,1.);
    Check(Near(Northern.ElevationDegrees,45.) && Northern.AzimuthDefined && Northern.AzimuthDegrees==0.
        && !Northern.LocalTimeDefined, "sun on rotation axis");
    const auto A=SolarAngles(-1.,1.e-12,0.,1.,0.,0.), B=SolarAngles(-1.,-1.e-12,0.,1.,0.,0.);
    Check(std::abs(std::remainder(A.LocalHours-B.LocalHours,24.))<1.e-10,"continuous date line");
    Check(!SolarAngles(0.,0.,0.,1.,0.,0.).Valid, "zero local direction rejected");
    Check(!SolarAngles(1.,0.,0.,std::numeric_limits<double>::quiet_NaN(),0.,0.).Valid,
        "nonfinite stellar direction rejected");
}
}
int main()
{
    TestFrameSchedule(); TestSolarGeometry();
    std::cout << "PASS fixed clock, catch-up, pause/resume, restore, frame partitions, four rotations and solar geometry\n";
}
