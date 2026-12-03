namespace SurveyWeather
{
    constexpr double DustOpacityM2PerKg = 430.; // Mineral mass extinction coefficient.

    struct FColumn
    {
        double Nitrogen = 0., CarbonDioxide = 0., Inert = 0.; // kg/m²
        double CondensedN = 0., CondensedCO2 = 0.;
        double GroundK = 0., AirHeat = 0.; // K and J/m²
        double AirDust = 0., SurfaceDust = 0.; // kg/m²
        FVector Wind = FVector::ZeroVector; // tangent, m/s

        double Gas() const { return Nitrogen + CarbonDioxide + Inert; }
        double HeatCapacity() const;
        double AirK() const;
    };

    struct FReading
    {
        double GroundK = 0., AirK = 0., PressurePa = 0., DustDepth = 0.;
        double DensityKgM3 = 0., GravityMS2 = 0.;
        FVector Wind = FVector::ZeroVector;
    };

    struct FInventory
    {
        double Nitrogen = 0., CarbonDioxide = 0., Inert = 0., Dust = 0.;
    };

    enum class EFaceWind
    {
        CentreAverage,
        IntegratedRotation
    };

    enum class EDustAdvection { DonorCell, FluxCorrected, LinearUpwind, LinearCentred };

    class FGlobe
    {
    public:
        static constexpr int Rings = 12, Sectors = 24, Count = Rings * Sectors + 2;
        static constexpr int ValuesPerColumn = 12;
        // The default shape is the historical on-disk schema. Alternate shapes are opt-in.
        void Initialize(int32 Body, int32 LatitudeRings = Rings, double DiffusivityM2S = 800.,
            bool bExchangeDust = true, EFaceWind FaceWind = EFaceWind::CentreAverage,
            EDustAdvection DustAdvection = EDustAdvection::DonorCell);
        int32 CellCount() const { return Normals.Num(); }
        double MaxStepSeconds() const { return StepLimit; }
        void Step(double Seconds, const FVector& SunDirection);
        // Finite-volume owner of a surface direction, or -1 for an invalid direction/grid.
        int32 ContainingCell(const FVector& Direction) const;
        FReading Read(const FVector& Direction) const;
        FReading ReadAtAltitude(const FVector& Direction, double AltitudeM) const;
        FInventory Inventory() const;
        void Pack(TArray<double>& Out) const;
        void Unpack(TConstArrayView<double> Data);
        static bool ValidData(TConstArrayView<double> Data, int32 LatitudeRings = Rings);
        const FColumn& Column(int32 Index) const { return Columns[Index]; }
        const FVector& Normal(int32 Index) const { return Normals[Index]; }
        double AreaM2() const { return CellArea; }
        static void ExchangePhase(FColumn& Column, double Gravity, double GroundCapacity, double Seconds);
    private:
        struct FFace { int32 A, B; FVector Across; double LengthOverArea, ArcM; };
        struct FWindStencil
        {
            int32 C, D;
            FVector WeightA, WeightB, WeightC, WeightD;
        };
        struct FDustBounds
        {
            double Minimum, Maximum, Gain, Loss;
        };
        // Allocated only for the opt-in transport experiment.
        TArray<FDustBounds> DustBounds;
        TArray<double> DustCorrections;
        struct FDustFaceGeometry
        {
            FVector GradientWeightA, GradientWeightB;
            FVector OffsetA, OffsetB;
        };
        TArray<FDustFaceGeometry> DustFaceGeometry;
        TArray<FVector> DustGradients;
        bool bCentredDust = false;
        void BuildDustGeometry();
        void ComputeDustGradients();
        double ReconstructedDustCorrection(int32 FaceIndex, double Volume, double HalfStepOverRadius) const;
        void LimitDustFluxes();
        void BuildWindStencils();
        int32 Index(int32 Ring, int32 Sector) const;
        int32 BodyId = 0, RingCount = Rings, SectorCount = Sectors;
        double PoleStep = 0., RingStep = 0., SectorAngle = 0.;
        double DustDiffusivity = 800., StepLimit = 30.;
        bool bDustExchange = true;
        double CellArea = 0., Gravity = 0., GroundCapacity = 0., StellarFlux = 0.;
        TArray<FVector> Normals;
        TArray<double> ReferenceK;
        TArray<FFace> Faces;
        TArray<FWindStencil> Stencils;
        TArray<FColumn> Columns, Next;
        TArray<FVector> Acceleration;
        TArray<double> Potential;
    };

    constexpr int32 GlobeCount = SurveyAtmosphere::PlanetCount;
    FVector EastAt(const FVector& Direction);
    double BaselineOpticalDepth(int32 Body);
    FVector SunAt(int32 Body, double Seconds, const FVector& InitialSun);
}
