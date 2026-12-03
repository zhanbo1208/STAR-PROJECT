#include "SurveyEnvironmentClock.h"
#include <cmath>

namespace SurveyWeather
{
namespace
{
    constexpr double Sigma = 5.670374419e-8, GasR = 8.314462618;
    constexpr double MN = .0280134, MC = .0440095, MA = .039948;
    constexpr double CpN = 29.12 / MN, CpC = 37.13 / MC, CpA = 20.79 / MA;
    constexpr double MaxWindMS = 95.;
    double ThermalRadiation(double K) { return Sigma * FMath::Square(K*K); }

    double SaturationPa(bool bCO2, double K)
    {
        // NIST Chemistry WebBook Antoine fits in bar. These inventories have pressures
        // below the CO2 triple point. Extend its measured frost curve with Clausius–Clapeyron.
        if (bCO2)
        {
            const double T = FMath::Clamp(K, 154.26, 195.89);
            const double Fitted = 1.e5 * std::pow(10., 6.81228 - 1301.679/(T - 3.494));
            return Fitted * std::exp((25900./GasR)*(1./T - 1./FMath::Max(20., K)));
        }
        // Only the measured liquid–vapour branch participates in nitrogen exchange.
        const double T = FMath::Clamp(K, 63.14, 126.);
        return K > 126. ? 3.4e6 : 1.e5 * std::pow(10., 3.7362 - 264.651/(T - 6.788));
    }

    void TransferPhase(FColumn& C, bool bCO2, double Gravity, double Capacity, double Dt)
    {
        double& Gas = bCO2 ? C.CarbonDioxide : C.Nitrogen;
        double& Condensed = bCO2 ? C.CondensedCO2 : C.CondensedN;
        if ((Gas + Condensed) <= 0. || (!bCO2 && C.GroundK < 63.14)) return;
        if (Condensed == 0. && C.GroundK > (bCO2 ? 216.58 : 126.)) return;
        const double Molar = bCO2 ? MC : MN;
        const double Latent = bCO2 ? 25900./MC : 5600./MN;
        const double Cp=bCO2?CpC:CpN;
        const double GroundHeatCapacity=Capacity+C.CondensedN*CpN+C.CondensedCO2*CpC;
        const double GasK=C.AirK();
        auto GroundAfter=[&](double Deposit)
        {
            const double TransferK=Deposit>=0.?GasK:C.GroundK;
            return (GroundHeatCapacity*C.GroundK+Deposit*(Latent+Cp*TransferK))/(GroundHeatCapacity+Deposit*Cp);
        };
        const double OtherMoles = (bCO2 ? C.Nitrogen/MN : C.CarbonDioxide/MC) + C.Inert/MA;
        auto Excess = [&](double Deposit)
        {
            const double Moles = (Gas-Deposit)/Molar;
            const double Partial = Gravity*(C.Gas()-Deposit)*Moles / FMath::Max(1.e-12, Moles+OtherMoles);
            return Partial-SaturationPa(bCO2,GroundAfter(Deposit));
        };
        const double Start = Excess(0.);
        if ((Start <= 0. && Condensed <= 0.) || (Start >= 0. && Gas <= 0.)) return;
        double Lower = Start > 0. ? 0. : -Condensed;
        double Upper = Start > 0. ? Gas : 0.;
        if (!bCO2) Lower=FMath::Max(Lower,(63.14-C.GroundK)*GroundHeatCapacity/(Latent+Cp*(C.GroundK-63.14)));
        if (Excess(Lower) <= 0.) Upper=Lower;
        else if (Excess(Upper) >= 0.) Lower=Upper;
        else for (int I=0; I<32; ++I)
        {
            const double Middle=.5*(Lower+Upper);
            if (Excess(Middle)>0.) Lower=Middle; else Upper=Middle;
        }
        const double Deposit = .5*(Lower+Upper)*-std::expm1(-Dt/180.);
        const double TransferK=Deposit>=0.?GasK:C.GroundK;
        C.GroundK=GroundAfter(Deposit);
        Gas-=Deposit;
        Condensed+=Deposit;
        C.AirHeat-=Deposit*Cp*TransferK;
    }
}

double FColumn::HeatCapacity() const { return Nitrogen*CpN + CarbonDioxide*CpC + Inert*CpA; }
double FColumn::AirK() const { return AirHeat/FMath::Max(1.e-12, HeatCapacity()); }
FVector SunAt(int32 Body,double Seconds,const FVector& InitialSun)
{
    const double Angle=SurveyEnvironment::RotationDegrees(Seconds,SurveyAtmosphere::GetPlanet(Body).RotationHours);
    return InitialSun.RotateAngleAxis(-Angle,FVector::ZAxisVector);
}
int32 FGlobe::Index(int32 Ring, int32 Sector) const
{
    return 1 + Ring * SectorCount + (Sector + SectorCount) % SectorCount;
}

// On a unit sphere a rigid wind is w cross n. Its normal flux along a face
// equals w dot (end - start). Reconstruct this integral from local tangent
// speeds so tilted rigid flows also preserve a uniform transported column.
void FGlobe::BuildWindStencils()
{
    const double HalfWidth = .5 * SectorAngle;
    const double MeanCos = std::sin(HalfWidth) / HalfWidth;
    for (const auto& F : Faces)
    {
        FWindStencil W{F.A, F.B, FVector::ZeroVector, FVector::ZeroVector,
            FVector::ZeroVector, FVector::ZeroVector};
        const FVector A = Normals[F.A], B = Normals[F.B];
        if (A.Z == B.Z)
        {
            // Average the east speed across the east-facing meridian. For rigid
            // flow it is a linear combination of cos(lat) and sin(lat). Integrate
            // both basis functions exactly using this row and its poleward neighbor.
            const int Row = (F.A - 1) / SectorCount;
            const int Sector = (F.A - 1) % SectorCount;
            const int Other = A.Z >= 0. ? Row + 1 : Row - 1;
            if (Other < 0 || Other >= RingCount)
                W.C = W.D = Other < 0 ? 0 : CellCount() - 1;
            else
            {
                W.C = Index(Other, Sector);
                W.D = Index(Other, Sector + 1);
            }
            const double Z = A.Z, Z2 = Normals[W.C].Z;
            const double H = std::sqrt(1. - Z*Z), H2 = std::sqrt(1. - Z2*Z2);
            const double Low = std::asin(Z-.5*RingStep), High = std::asin(Z+.5*RingStep);
            const double MeanH = RingStep / (High-Low);
            const double MeanZ = (std::cos(Low)-std::cos(High))/((High-Low)*std::cos(HalfWidth));
            const double Det = H*Z2 - H2*Z;
            const double ThisWeight = .5*(MeanH*Z2-H2*MeanZ)/Det;
            const double OtherWeight = .5*(H*MeanZ-MeanH*Z)/Det;
            const FVector EastA = EastAt(A), EastB = EastAt(B);
            W.WeightA = ThisWeight * EastA;
            W.WeightB = ThisWeight * EastB;
            W.WeightC = OtherWeight * EastA;
            W.WeightD = OtherWeight * EastB;
        }
        else
        {
            // North speed in a rigid flow is independent of latitude; average
            // it over the face longitude, using the same tangent basis at the cap.
            const FVector East = EastAt(F.A == 0 ? B : A);
            W.WeightA = (.5 * MeanCos) * FVector::CrossProduct(A, East);
            W.WeightB = (.5 * MeanCos) * FVector::CrossProduct(B, East);
        }
        Stencils.Add(W);
    }
}

#include "SurveyDustReconstruction.inl"

void FGlobe::Initialize(int32 Body, int32 LatitudeRings, double DiffusivityM2S, bool bExchangeDust, EFaceWind FaceWind, EDustAdvection DustAdvection)
{
    RingCount = FMath::Clamp(LatitudeRings, 4, 48);
    SectorCount = 2 * RingCount;
    const int32 CellTotal = RingCount * SectorCount + 2;
    PoleStep = 2. / CellTotal;
    RingStep = PoleStep * SectorCount;
    SectorAngle = 2. * UE_DOUBLE_PI / SectorCount;
    DustDiffusivity = FMath::IsFinite(DiffusivityM2S) ? FMath::Clamp(DiffusivityM2S, 0., 1.e6) : 800.;
    bDustExchange = bExchangeDust;
    StepLimit = 30.;
    BodyId=FMath::Clamp(Body,0,GlobeCount-1);
    const auto& P=SurveyAtmosphere::GetPlanet(BodyId);
    const double Radius=P.RadiusKm*1000.;
    CellArea=4.*UE_DOUBLE_PI*Radius*Radius/CellTotal;
    Gravity=SurveyAtmosphere::GravityAtAltitude(P,0.);
    constexpr double SurfaceHeat[] = {3.2e5, 1.7e5, 2.9e5, 2.2e5}; // J/(m² K), active skin
    GroundCapacity=SurfaceHeat[BodyId];
    StellarFlux=3.12*ThermalRadiation(P.SurfaceTemperatureK-P.PoleCoolingK/3.);
    Normals.SetNum(CellTotal); ReferenceK.SetNum(CellTotal);
    Normals[0]=-FVector::ZAxisVector;
    Normals.Last()=FVector::ZAxisVector;
    for (int R=0; R<RingCount; ++R)
    {
        const double Z=-1.+PoleStep+(R+.5)*RingStep;
        const double Horizontal=std::sqrt(1.-Z*Z);
        for (int S=0; S<SectorCount; ++S)
            Normals[Index(R,S)]={Horizontal*std::cos(S*SectorAngle), Horizontal*std::sin(S*SectorAngle),Z};
    }
    Faces.Reset();
    auto Face=[&](int A,int B,double Metres)
    {
        Faces.Add({A,B,(Normals[B]-Normals[A]).GetSafeNormal(),Metres/CellArea,
            Radius*std::acos(FMath::Clamp(Normals[A].Dot(Normals[B]),-1.,1.))});
    };
    for (int R=0; R<RingCount; ++R)
    {
        const double Bottom=-1.+PoleStep+R*RingStep, Top=Bottom+RingStep;
        for (int S=0; S<SectorCount; ++S)
        {
            Face(Index(R,S),Index(R,S+1),Radius*(std::asin(Top)-std::asin(Bottom)));
            if (R==0) Face(0,Index(0,S),Radius*std::sqrt(1.-Bottom*Bottom)*SectorAngle);
            Face(Index(R,S),R+1==RingCount?CellTotal-1:Index(R+1,S),Radius*std::sqrt(1.-Top*Top)*SectorAngle);
        }
    }
    const bool bReconstruct = DustAdvection == EDustAdvection::LinearUpwind || DustAdvection == EDustAdvection::LinearCentred;
    bCentredDust = DustAdvection == EDustAdvection::LinearCentred;
    DustFaceGeometry.Reset();
    DustGradients.SetNum(bReconstruct ? CellTotal : 0);
    if (bReconstruct) BuildDustGeometry();
    const bool bLimitDust = bReconstruct || DustAdvection == EDustAdvection::FluxCorrected;
    DustBounds.SetNum(bLimitDust ? CellTotal : 0);
    DustCorrections.SetNum(bLimitDust ? Faces.Num() : 0);
    Stencils.Reset();
    if (FaceWind == EFaceWind::IntegratedRotation) BuildWindStencils();

    // Bound every donor's total outgoing upwind and diffusive flux. The validated
    // journal can contain winds up to 96 m/s before the first momentum update.
    TArray<double> LossRates;
    LossRates.Init(0., CellTotal);
    for (int32 FaceIndex = 0; FaceIndex < Faces.Num(); ++FaceIndex)
    {
        const auto& F = Faces[FaceIndex];
        double SpeedBound = 96.;
        if (!Stencils.IsEmpty())
        {
            const auto& W = Stencils[FaceIndex];
            SpeedBound *= W.WeightA.Size() + W.WeightB.Size() + W.WeightC.Size() + W.WeightD.Size();
        }
        const double Rate = F.LengthOverArea * (SpeedBound + DustDiffusivity / F.ArcM);
        LossRates[F.A] += Rate;
        LossRates[F.B] += Rate;
    }
    for (const double Rate : LossRates) StepLimit = FMath::Min(StepLimit, .8 / Rate);

    const double Mass=P.AtmosphereMassKg/(CellTotal*CellArea);
    const double Molecular=P.Gas.Nitrogen*MN+P.Gas.CarbonDioxide*MC+P.Gas.Argon*MA;
    double MeanZ2=0.;
    for (const FVector& N : Normals) MeanZ2+=N.Z*N.Z/CellTotal;
    Columns.Init(FColumn{},CellTotal); Next.SetNum(CellTotal); Potential.SetNum(CellTotal); Acceleration.SetNum(CellTotal);
    for (int I=0; I<CellTotal; ++I)
    {
        const FVector N=Normals[I];
        const double ColumnMass=Mass*(1.+.014*(N.Z*N.Z-MeanZ2));
        auto& C=Columns[I];
        C.Nitrogen=ColumnMass*P.Gas.Nitrogen*MN/Molecular;
        C.CarbonDioxide=ColumnMass*P.Gas.CarbonDioxide*MC/Molecular;
        C.Inert=ColumnMass*P.Gas.Argon*MA/Molecular;
        C.GroundK=ReferenceK[I]=P.SurfaceTemperatureK-P.PoleCoolingK*N.Z*N.Z;
        C.AirHeat=C.HeatCapacity()*C.GroundK;
        C.AirDust=BaselineOpticalDepth(BodyId)/DustOpacityM2PerKg;
        C.SurfaceDust=.08;
        const FVector East=FVector::CrossProduct(FVector::ZAxisVector,N).GetSafeNormal();
        const auto Wind=SurveyAtmosphere::Sample(P,0.,std::asin(N.Z));
        C.Wind=East*Wind.EastWindMS+FVector::CrossProduct(N,East)*Wind.NorthWindMS;
    }
}

void FGlobe::ExchangePhase(FColumn& C,double Gravity,double Capacity,double Dt)
{
    TransferPhase(C,true,Gravity,Capacity,Dt);
    TransferPhase(C,false,Gravity,Capacity,Dt);
}

// Limit the correction to donor-cell transport using the combined requests of
// all faces of each equal-area cell. The conservative low-order solution is
// admissible even where winds converge and compress the airborne column.
void FGlobe::LimitDustFluxes()
{
    for (int32 I = 0; I < CellCount(); ++I)
    {
        const double Q = Columns[I].AirDust, Low = Next[I].AirDust;
        DustBounds[I] = {FMath::Min(Q, Low), FMath::Max(Q, Low), 0., 0.};
    }
    for (int32 I = 0; I < Faces.Num(); ++I)
    {
        const auto& Face = Faces[I];
        auto& A = DustBounds[Face.A];
        auto& B = DustBounds[Face.B];
        const double Left = Columns[Face.A].AirDust, Right = Columns[Face.B].AirDust;
        A.Minimum = FMath::Min(A.Minimum, Right);
        A.Maximum = FMath::Max(A.Maximum, Right);
        B.Minimum = FMath::Min(B.Minimum, Left);
        B.Maximum = FMath::Max(B.Maximum, Left);
        const double Correction = DustCorrections[I];
        A.Loss += FMath::Max(0., Correction);
        B.Gain += FMath::Max(0., Correction);
        A.Gain += FMath::Max(0., -Correction);
        B.Loss += FMath::Max(0., -Correction);
    }
    auto Fraction = [](double Room, double Request)
    {
        // Headroom covers roundoff while summing up to 96 incident cap faces.
        return Request > 0. ? FMath::Min(1., (1.-1.e-13)*(Room/Request)) : 1.;
    };
    for (int32 I = 0; I < CellCount(); ++I)
    {
        auto& Bound = DustBounds[I];
        const double Low = Next[I].AirDust;
        Bound.Gain = Fraction(Bound.Maximum-Low, Bound.Gain);
        Bound.Loss = Fraction(Low-Bound.Minimum, Bound.Loss);
    }
    for (int32 I = 0; I < Faces.Num(); ++I)
    {
        const auto& Face = Faces[I];
        const auto& A = DustBounds[Face.A];
        const auto& B = DustBounds[Face.B];
        const double Correction = DustCorrections[I];
        double Accepted = Correction * (Correction >= 0.
            ? FMath::Min(A.Loss, B.Gain) : FMath::Min(B.Loss, A.Gain));
        // Multiplying a subnormal request by the ratio can round it up. Cap the
        // paired transfer by the donor actually remaining after earlier faces.
        if (!DustGradients.IsEmpty())
            Accepted = FMath::Clamp(Accepted, -Next[Face.B].AirDust, Next[Face.A].AirDust);
        Next[Face.A].AirDust -= Accepted;
        Next[Face.B].AirDust += Accepted;
    }
}

void FGlobe::Step(double Seconds,const FVector& Sun)
{
    const int32 CellTotal = CellCount();
    if (CellTotal == 0 || !FMath::IsFinite(Seconds)) return;
    const auto& P=SurveyAtmosphere::GetPlanet(BodyId);
    const double Mass=P.AtmosphereMassKg/(CellTotal*CellArea);
    const double Rotation=2.*UE_DOUBLE_PI/(P.RotationHours*3600.);
    while (Seconds>1.e-9)
    {
        const double Dt=FMath::Min(StepLimit,Seconds);
        Seconds-=Dt;
        Next=Columns;
        const double HalfStepOverRadius = .5 * Dt / (1000. * P.RadiusKm);
        if (!DustGradients.IsEmpty()) ComputeDustGradients();
        for (int I=0; I<CellTotal; ++I)
        {
            const auto& C=Columns[I];
            const double Moles=C.Nitrogen/MN+C.CarbonDioxide/MC+C.Inert/MA;
            // Geopotential on a pressure surface half a scale height above the ground.
            Potential[I]=GasR*Moles/C.Gas()*(C.AirK()*(.5+std::log(C.Gas()/Mass)));
            Acceleration[I]=FVector::ZeroVector;
        }
        for (int32 FaceIndex = 0; FaceIndex < Faces.Num(); ++FaceIndex)
        {
            const auto& F = Faces[FaceIndex];
            const auto& A=Columns[F.A]; const auto& B=Columns[F.B];
            const FVector Force=-.5*F.LengthOverArea*(Potential[F.B]-Potential[F.A])*F.Across;
            Acceleration[F.A]+=Force;
            Acceleration[F.B]+=Force;
            double Speed = (.5*(A.Wind+B.Wind)).Dot(F.Across);
            if (!Stencils.IsEmpty())
            {
                const auto& W = Stencils[FaceIndex];
                Speed = A.Wind.Dot(W.WeightA) + B.Wind.Dot(W.WeightB)
                    + Columns[W.C].Wind.Dot(W.WeightC) + Columns[W.D].Wind.Dot(W.WeightD);
            }
            const auto& Donor=Speed>=0.?A:B;
            auto& NA=Next[F.A]; auto& NB=Next[F.B];
            const double Volume=Speed*F.LengthOverArea*Dt;
            auto Move=[Volume](double Value,double& Left,double& Right)
            {
                const double Flux=Volume*Value;
                Left-=Flux; Right+=Flux;
            };
            Move(Donor.Nitrogen,NA.Nitrogen,NB.Nitrogen);
            Move(Donor.CarbonDioxide,NA.CarbonDioxide,NB.CarbonDioxide);
            Move(Donor.Inert,NA.Inert,NB.Inert);
            Move(Donor.AirHeat,NA.AirHeat,NB.AirHeat);
            Move(Donor.AirDust,NA.AirDust,NB.AirDust);
            if (!DustCorrections.IsEmpty())
            {
                const double Courant = FMath::Abs(Volume);
                DustCorrections[FaceIndex] = DustGradients.IsEmpty()
                    ? .5*Courant*(1.-Courant)*(B.AirDust-A.AirDust)
                    : ReconstructedDustCorrection(FaceIndex, Volume, HalfStepOverRadius);
            }
            const double Mixing=DustDiffusivity*Dt*F.LengthOverArea/F.ArcM*(A.AirDust-B.AirDust);
            NA.AirDust-=Mixing; NB.AirDust+=Mixing;
        }
        if (!DustCorrections.IsEmpty()) LimitDustFluxes();
        for (int I=0; I<CellTotal; ++I)
        {
            auto& C=Next[I];
            const FVector& N=Normals[I];
            // Implicit midpoint for Rayleigh drag and Coriolis. At zero drag and
            // zero pressure gradient this rotates a tangent wind without adding energy.
            const double Turn = Dt * Rotation * N.Z;
            const double Drag = .5 * Dt / 14400.;
            const FVector Wind = FVector::VectorPlaneProject(C.Wind, N);
            const FVector Rhs = (1. - Drag) * Wind - Turn * FVector::CrossProduct(N, Wind)
                + Dt * FVector::VectorPlaneProject(Acceleration[I], N);
            const double Diagonal = 1. + Drag;
            C.Wind = ((Diagonal * Rhs - Turn * FVector::CrossProduct(N, Rhs))
                / (Diagonal * Diagonal + Turn * Turn)).GetClampedToMaxSize(MaxWindMS);
            const double Solar=StellarFlux*FMath::Max(0.,N.Dot(Sun));
            const double Down=.22*ThermalRadiation(ReferenceK[I]);
            const double AirCapacity=FMath::Max(1.e-12,C.HeatCapacity());
            const double SkinCapacity=GroundCapacity+C.CondensedN*CpN+C.CondensedCO2*CpC;
            const double Radiative=Solar+Down-ThermalRadiation(C.GroundK);
            constexpr double Conductance=2.8;
            double Sensible=Conductance*(C.GroundK-C.AirHeat/AirCapacity);
            // Thin air can relax much faster than the transport timestep. Keep the historical
            // Euler increment for resolved exchange; use the forced two-reservoir solution
            // before that increment can overshoot. Radiation is frozen during this substep.
            const double CapacitySum=AirCapacity+SkinCapacity;
            if (2.*Conductance*Dt*CapacitySum > AirCapacity*SkinCapacity)
            {
                const double X=Conductance*Dt*(1./AirCapacity+1./SkinCapacity);
                const double Response=-std::expm1(-X)/X;
                const double Exact=Sensible*Response+Radiative*(AirCapacity/CapacitySum)*(1.-Response);
                const double T=FMath::Min(1.,2.*X-1.);
                const double Blend=T*T*(3.-2.*T);
                Sensible=(1.-Blend)*Sensible+Blend*Exact;
            }
            C.GroundK+=Dt*(Radiative-Sensible)/SkinCapacity;
            C.AirHeat+=Dt*Sensible;
            if (bDustExchange)
            {
                const double LiftRate = FMath::Max(0., C.Wind.Size() - 6.) * 1.e-7;
                constexpr double SettleRate = 1. / 172800.;
                const double Rate = LiftRate + SettleRate;
                const double Transfer = (LiftRate * C.SurfaceDust - SettleRate * C.AirDust)
                    * (-std::expm1(-Dt * Rate) / Rate);
                C.AirDust += Transfer;
                C.SurfaceDust -= Transfer;
            }
            ExchangePhase(C,Gravity,GroundCapacity,Dt);
        }
        Swap(Columns,Next);
    }
}

FVector EastAt(const FVector& Direction)
{
    const double Longitude=std::atan2(Direction.Y,Direction.X);
    return FVector(-std::sin(Longitude),std::cos(Longitude),0.);
}

int32 FGlobe::ContainingCell(const FVector& Direction) const
{
    if (Columns.IsEmpty() || !FMath::IsFinite(Direction.SizeSquared())) return -1;
    const FVector N=Direction.GetSafeNormal();
    if (N.SizeSquared()<.5) return -1;
    if (N.Z< -1.+PoleStep) return 0;
    if (N.Z>=1.-PoleStep) return CellCount()-1;
    const int Row=FMath::Clamp(FMath::FloorToInt((N.Z+1.-PoleStep)/RingStep),0,RingCount-1);
    const int Sector=FMath::FloorToInt(std::atan2(N.Y,N.X)/SectorAngle+.5);
    return Index(Row,Sector);
}

FReading FGlobe::Read(const FVector& Direction) const
{
    FReading Out;
    if (Columns.IsEmpty()) return Out;
    const FVector N=Direction.GetSafeNormal();
    const double Longitude=std::atan2(N.Y,N.X)/SectorAngle;
    const int S=FMath::FloorToInt(Longitude);
    const double ES=Longitude-S;
    const double Row=(N.Z-(-1.+PoleStep+.5*RingStep))/RingStep;
    int R=FMath::FloorToInt(Row);
    double NS=Row-R;
    if (R<0) {R=-1; NS=FMath::Clamp((N.Z+1.)/(PoleStep+.5*RingStep),0.,1.);}
    else if (R>=RingCount-1) {R=RingCount-1; NS=FMath::Clamp(1.-(1.-N.Z)/(PoleStep+.5*RingStep),0.,1.);}
    double ColumnMoles=0.;
    auto Sample=[&](int RowIndex,int Sector,double Weight)
    {
        const auto& C=Columns[RowIndex<0?0:(RowIndex>=RingCount?CellCount()-1:Index(RowIndex,Sector))];
        Out.GroundK+=Weight*C.GroundK;
        Out.AirK+=Weight*C.AirK();
        Out.PressurePa+=Weight*C.Gas()*Gravity;
        ColumnMoles+=Weight*(C.Nitrogen/MN+C.CarbonDioxide/MC+C.Inert/MA);
        Out.Wind+=Weight*C.Wind;
        Out.DustDepth+=Weight*C.AirDust*DustOpacityM2PerKg;
    };
    Sample(R,S,(1.-ES)*(1.-NS)); Sample(R,S+1,ES*(1.-NS));
    Sample(R+1,S,(1.-ES)*NS); Sample(R+1,S+1,ES*NS);
    Out.GravityMS2=Gravity;
    if (ColumnMoles>0. && Out.AirK>0.)
    {
        const double MolarMass=(Out.PressurePa/Gravity)/ColumnMoles;
        Out.DensityKgM3=Out.PressurePa*MolarMass/(GasR*Out.AirK);
    }
    Out.Wind=FVector::VectorPlaneProject(Out.Wind,N);
    return Out;
}

FReading FGlobe::ReadAtAltitude(const FVector& Direction,double AltitudeM) const
{
    const FVector Normal=Direction.GetSafeNormal();
    FReading Out=Read(Normal);
    const auto& Planet=SurveyAtmosphere::GetPlanet(BodyId);
    const double Latitude=std::asin(FMath::Clamp(Normal.Z,-1.,1.));
    const auto Height=SurveyAtmosphere::Sample(Planet,AltitudeM,Latitude);
    Out.GravityMS2=Height.GravityMS2;
    if (Height.PressurePa<=0. || Out.PressurePa<=0.)
    {
        Out.AirK=Out.PressurePa=Out.DensityKgM3=0.;
        Out.Wind=FVector::ZeroVector;
        return Out;
    }

    const auto Datum=SurveyAtmosphere::Sample(Planet,0.,Latitude);
    // Integrate hydrostatic pressure using the sampled column's mixture and
    // temperature, retaining the equilibrium profile's normalized lapse shape.
    const double InverseScaleRatio = Datum.PressurePa * Out.DensityKgM3
        / (Datum.DensityKgM3 * Out.PressurePa);
    const double PressureRatio = std::pow(Height.PressurePa / Datum.PressurePa, InverseScaleRatio);
    const double TemperatureRatio=Height.TemperatureK/Datum.TemperatureK;
    Out.PressurePa*=PressureRatio;
    Out.AirK*=TemperatureRatio;
    Out.DensityKgM3*=PressureRatio/TemperatureRatio;
    const FVector East=EastAt(Normal),North=FVector::CrossProduct(Normal,East);
    const FVector SurfaceAnomaly=Out.Wind-East*Datum.EastWindMS-North*Datum.NorthWindMS;
    Out.Wind=East*Height.EastWindMS+North*Height.NorthWindMS+SurfaceAnomaly*Height.SurfaceWindWeight;
    return Out;
}

FInventory FGlobe::Inventory() const
{
    FInventory M;
    for (const auto& C : Columns)
    {
        M.Nitrogen+=(C.Nitrogen+C.CondensedN)*CellArea;
        M.CarbonDioxide+=(C.CarbonDioxide+C.CondensedCO2)*CellArea;
        M.Inert+=C.Inert*CellArea;
        M.Dust+=(C.AirDust+C.SurfaceDust)*CellArea;
    }
    return M;
}
void FGlobe::Pack(TArray<double>& Out) const
{
    for (const auto& C : Columns)
        Out.Append({C.Nitrogen,C.CarbonDioxide,C.Inert,C.CondensedN,C.CondensedCO2,C.GroundK,
            C.AirHeat,C.AirDust,C.SurfaceDust,C.Wind.X,C.Wind.Y,C.Wind.Z});
}
bool FGlobe::ValidData(TConstArrayView<double> Data, int32 LatitudeRings)
{
    if (LatitudeRings < 4 || LatitudeRings > 48) return false;
    const int32 CellTotal = 2 * LatitudeRings * LatitudeRings + 2;
    if (Data.Num()!=CellTotal*ValuesPerColumn) return false;
    for (int I=0; I<Data.Num(); I+=ValuesPerColumn)
    {
        for (int J=0; J<ValuesPerColumn; ++J)
            if (!FMath::IsFinite(Data[I+J]) || (J<9 && Data[I+J]<0.)) return false;
        // Reject finite corrupt payloads that would overflow a later heat or flux calculation.
        for (const int J : {0, 1, 2, 3, 4, 7, 8})
            if (Data[I+J] > 1.e8) return false;
        const double Capacity=Data[I]*CpN+Data[I+1]*CpC+Data[I+2]*CpA;
        if (Capacity<1.e-6 || Data[I+5]<20. || Data[I+5]>1000. ||
            Data[I+6]<20.*Capacity || Data[I+6]>1000.*Capacity ||
            FVector(Data[I+9],Data[I+10],Data[I+11]).SizeSquared()>96.*96.) return false;
    }
    return true;
}
void FGlobe::Unpack(TConstArrayView<double> Data)
{
    check(Data.Num()==CellCount()*ValuesPerColumn);
    for (int I=0; I<CellCount(); ++I)
    {
        const double* V=Data.GetData()+I*ValuesPerColumn;
        Columns[I]={V[0],V[1],V[2],V[3],V[4],V[5],V[6],V[7],V[8],FVector(V[9],V[10],V[11])};
    }
}
}
