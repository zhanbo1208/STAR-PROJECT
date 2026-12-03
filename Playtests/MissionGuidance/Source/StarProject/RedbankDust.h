#pragma once

#include "CoreMinimal.h"

namespace SurveyWeather
{
    // Control volumes run across the exposed ore road from the loading plant to the gallery.
    class FRedbankDust
    {
    public:
        static constexpr int Bands=24;
        static constexpr double WidthM=2., NorthEdgeM=40., GalleryY=2.;
        void Reset();
        void Step(double Seconds,double BlastPhaseSeconds,double RegionalNorthMS);
        // Numerical open-boundary mode. The caller debits ImportedKg and credits ExportedKg
        // to the parent cell once per interval. Open inventories need their own save schema.
        struct FBoundaryExchange { double ImportedKg=0., ExportedKg=0.; };
        FBoundaryExchange StepOpen(double Seconds,double Start,double RegionalNorthMS,
            double InletColumnKgM2,double AvailableKg);
        // Fraction of the above-datum parent dust column captured by a road inlet with an
        // exponentially decreasing capture efficiency. Pass the result times the upstream
        // suspended column to StepOpen; supply the parent reservoir separately in kg.
        static double InletCaptureFraction(double RoadDatumAltitudeM,double ParentDustScaleHeightM);
        double Extinction(double EastM,double NorthM,double EyeHeightM) const;
        bool InGallery(double EastM,double NorthM,double HeightM) const;
        static double CrosswindMS(double Elapsed,double RegionalNorthMS);
        double MassKg() const;
        void Pack(TArray<double>& Out) const;
        double BandMass(int Index) const { return AirKg[Index]; }
        bool Unpack(TConstArrayView<double> Values);
        // The coupled checkpoint owns both cumulative fluxes, the parent globe and clock.
        bool UnpackOpen(TConstArrayView<double> Values,const FBoundaryExchange& Cumulative);
        static bool ValidData(TConstArrayView<double> Values);
        static constexpr int PackedCount=Bands+2;
    private:
        void Advance(double Seconds,double Start,double RegionalNorthMS,double InletColumnKgM2,
            double AvailableKg,FBoundaryExchange* Exchange);
        double LoadKg=320., SettledKg=0.;
        double AirKg[Bands]={};
    };
}
