#pragma once

#include "GinkgoStreet.h"
#include "MeridianCity.h"

// Stop indices are zero based. Position is in inter-station spans, not a
// world distance. The rigid car pair and its seats share one wheel datum.
struct FGinkgoLine
{
    using EPhase=MeridianCity::ERailPhase;
    int At=0, To=0, Waiting=INDEX_NONE, Direction=1;
    EPhase Phase=EPhase::Open;
    double Position=0., Aperture=1., Elapsed=0., Speed=0.;
    static constexpr double Slide=1.25, Ramp=14.;
    double Duration() const {return 15.*(1+FMath::Abs(To-At));}
    double Remaining() const {return Phase==EPhase::Running?Duration()-Elapsed:0.;}
    bool Open(int Stop) const {return At==Stop && Phase==EPhase::Open;}
    int Next() const {return At==0?1:At==GinkgoStreet::Stops-1?At-1:At+Direction;}
    FQuat Rotation() const {return FQuat(FVector::XAxisVector,FMath::DegreesToRadians(Position*GinkgoStreet::AngleStep));}
    FTransform Pose() const {
        return FTransform(FVector(0.,0.,-100.*GinkgoStreet::ServiceDrop))*GinkgoStreet::Frame()*FTransform(Rotation());
    }
    static int Platform(FVector WheelCm,FVector& AtMetres);
    static int Coach(FVector P);
    static bool Door(double Y,double Clearance);
    static bool InThreshold(FVector P) {
        return P.X>14.97 && P.X<16.69 && P.Z>.1 && P.Z<2.91 && Door(P.Y,-.25);
    }
    void Request(int Stop);
    void Advance(double Seconds,bool Occupied);
    FString State() const;
};

