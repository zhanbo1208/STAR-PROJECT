// Included inside SurveyWeather by the shared weather kernel. All coordinates here
// are on the unit sphere; multiplication by Volume converts face values to column transfers.
void FGlobe::BuildDustGeometry()
{
    struct FFit
    {
        FVector East, North, Centroid;
        double XX = 0., XY = 0., YY = 0.;
    };
    TArray<FFit> Fits;
    Fits.SetNum(CellCount());
    auto HorizontalIntegral = [](double Z)
    {
        return .5 * (Z * std::sqrt(FMath::Max(0., 1.-Z*Z)) + std::asin(Z));
    };
    const double HalfWidth = .5*SectorAngle, Sinc = std::sin(HalfWidth)/HalfWidth;
    for (int32 I = 0; I < CellCount(); ++I)
    {
        auto& Fit = Fits[I];
        const FVector N = Normals[I];
        Fit.East = EastAt(N);
        Fit.North = FVector::CrossProduct(N, Fit.East);
        if (I == 0 || I == CellCount()-1)
            Fit.Centroid = N * (1.-.5*PoleStep);
        else
        {
            const double Low = N.Z-.5*RingStep, High = N.Z+.5*RingStep;
            const double Horizontal = (HorizontalIntegral(High)-HorizontalIntegral(Low))*Sinc/RingStep;
            const double Longitude = ((I-1)%SectorCount)*SectorAngle;
            Fit.Centroid = FVector(Horizontal*std::cos(Longitude),Horizontal*std::sin(Longitude),N.Z);
        }
    }

    // Inverse squared tangent distance weights keep wide cap stencils well conditioned.
    auto Accumulate = [](FFit& Fit, const FVector& Displacement)
    {
        const double X = Fit.East.Dot(Displacement), Y = Fit.North.Dot(Displacement);
        const double Weight = 1./(X*X+Y*Y);
        Fit.XX += Weight*X*X;
        Fit.XY += Weight*X*Y;
        Fit.YY += Weight*Y*Y;
    };
    for (const auto& Face : Faces)
    {
        const FVector Difference = Fits[Face.B].Centroid-Fits[Face.A].Centroid;
        Accumulate(Fits[Face.A], Difference);
        Accumulate(Fits[Face.B], -Difference);
    }
    auto GradientWeight = [](const FFit& Fit, const FVector& Displacement)
    {
        const double X = Fit.East.Dot(Displacement), Y = Fit.North.Dot(Displacement);
        const double Scale = 1./((X*X+Y*Y)*(Fit.XX*Fit.YY-Fit.XY*Fit.XY));
        return Scale*((Fit.YY*X-Fit.XY*Y)*Fit.East+(Fit.XX*Y-Fit.XY*X)*Fit.North);
    };
    DustFaceGeometry.Reserve(Faces.Num());
    for (const auto& Face : Faces)
    {
        const FVector A = Normals[Face.A], B = Normals[Face.B];
        const bool bEastFace = A.Z == B.Z;
        const int32 Interior = Face.A == 0 ? Face.B : Face.A;
        const double Longitude = ((Interior-1)%SectorCount)*SectorAngle + (bEastFace ? HalfWidth : 0.);
        double Z, Horizontal;
        if (bEastFace)
        {
            const double Low = std::asin(A.Z-.5*RingStep), High = std::asin(A.Z+.5*RingStep);
            Z = (std::cos(Low)-std::cos(High))/(High-Low);
            Horizontal = RingStep/(High-Low);
        }
        else
        {
            Z = Face.A == 0 ? -1.+PoleStep : A.Z+.5*RingStep;
            Horizontal = Sinc*std::sqrt(FMath::Max(0.,1.-Z*Z));
        }
        const FVector FaceMean(Horizontal*std::cos(Longitude), Horizontal*std::sin(Longitude), Z);
        const auto& Left = Fits[Face.A];
        const auto& Right = Fits[Face.B];
        const FVector D = Right.Centroid-Left.Centroid;
        DustFaceGeometry.Add({GradientWeight(Left,D), GradientWeight(Right,-D),
            FaceMean-Left.Centroid, FaceMean-Right.Centroid});
    }
}

void FGlobe::ComputeDustGradients()
{
    for (FVector& Gradient : DustGradients) Gradient = FVector::ZeroVector;
    for (int32 I = 0; I < Faces.Num(); ++I)
    {
        const auto& Face = Faces[I];
        const auto& Geometry = DustFaceGeometry[I];
        const double Jump = Columns[Face.B].AirDust-Columns[Face.A].AirDust;
        DustGradients[Face.A] += Jump*Geometry.GradientWeightA;
        DustGradients[Face.B] += -Jump*Geometry.GradientWeightB;
    }
}

double FGlobe::ReconstructedDustCorrection(int32 I, double Volume, double HalfStepOverRadius) const
{
    const auto& Face = Faces[I];
    const auto& Geometry = DustFaceGeometry[I];
    auto Increment = [&](int32 Cell, const FVector& Offset)
    {
        return DustGradients[Cell].Dot(Offset-HalfStepOverRadius*Columns[Cell].Wind);
    };
    if (!bCentredDust)
        return Volume*(Volume >= 0. ? Increment(Face.A,Geometry.OffsetA) : Increment(Face.B,Geometry.OffsetB));

    // Express the centered value relative to the upwind value. Equal fields give
    // identically zero correction, even for a large constant background.
    const double Jump = Columns[Face.B].AirDust-Columns[Face.A].AirDust;
    return .5*Volume*((Volume >= 0. ? Jump : -Jump)
        + Increment(Face.A,Geometry.OffsetA) + Increment(Face.B,Geometry.OffsetB));
}
