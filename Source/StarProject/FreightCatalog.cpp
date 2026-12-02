#include "FreightCatalog.h"
#include "SurveyTerrain.h"
#include "SurveyGeology.h"
#include "SurveySettlement.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
constexpr double R=SurveyTerrain::MeanRadius;
FVector East(FVector N)
{
    const FVector E=FVector::UpVector.Cross(N).GetSafeNormal();
    return E.IsNearlyZero()?FVector::YAxisVector:E;
}
FVector Surface(FVector P) { return P.GetSafeNormal()*SurveyTerrain::GroundRadius(P); }
FVector Offset(FVector N,double Angle,double Arc)
{
    const FVector E=East(N), North=N.Cross(E);
    return N*FMath::Cos(Arc)+(North*FMath::Cos(Angle)+E*FMath::Sin(Angle))*FMath::Sin(Arc);
}
// The area of a spherical cap is linear in (1 - cos(radius)).
FVector Annulus(FRandomStream& Stream,FVector N,double InnerKm,double OuterKm)
{
    const double CosA=FMath::Lerp(FMath::Cos(InnerKm*1.e5/R),FMath::Cos(OuterKm*1.e5/R),double(Stream.FRand()));
    return Offset(N,Stream.FRand()*2.*PI,FMath::Acos(CosA)).GetSafeNormal();
}
FIntVector Bin(FVector P)
{
    return FIntVector(FMath::FloorToInt(P.X/4.e5),FMath::FloorToInt(P.Y/4.e5),FMath::FloorToInt(P.Z/4.e5));
}
FVector2D PadHalf(const FFreightSite& S) { return S.Hub()?FVector2D(46,30):FVector2D(18,13); }
double Grade(FVector P)
{
    const FVector U=P.GetSafeNormal(),E=East(U),N=U.Cross(E);
    const FVector T=(Surface(P+E*200.)-Surface(P-E*200.)).Cross(Surface(P+N*200.)-Surface(P-N*200.)).GetSafeNormal();
    return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(U.Dot(T),-1.,1.)));
}
const TCHAR* Regions[]={TEXT("Aster"),TEXT("Vesper"),TEXT("Kestrel"),TEXT("Caldera"),TEXT("Boreal"),TEXT("Austral")};
}
double FreightCatalog::DistanceKm(const FVector& A,const FVector& B)
{
    const FVector U=A.GetSafeNormal(),V=B.GetSafeNormal();
    return R*1.e-5*FMath::Atan2(U.Cross(V).Size(),U.Dot(V));
}
double FreightCatalog::Bearing(const FVector& A,const FVector& B)
{
    const FVector N=A.GetSafeNormal(),E=East(N);
    return FMath::Fmod(360.+FMath::RadiansToDegrees(FMath::Atan2(B.Dot(E),B.Dot(N.Cross(E)))),360.);
}
const TCHAR* FFreightSite::ScaleName() const
{
    return Hub()?TEXT("Regional freight"):Scale==EFreightScale::Small?TEXT("Small mine"):TEXT("Medium mine");
}
FVector2D FFreightSite::HalfExtent() const
{
    return Hub()?FVector2D(1500,1350):Scale==EFreightScale::Medium?FVector2D(102,75):FVector2D(65,40);
}
FVector FFreightSite::At(double X,double Y,double Height) const
{
    const FVector P=Surface(Frame.TransformPosition(FVector(X,Y,0.)*100.));
    return P+P.GetSafeNormal()*Height*100.;
}
TArray<FVector2D> FFreightSite::Berths() const
{
    if(Hub()) return {{0,0},{-960,-810},{960,-810},{-960,810},{960,810},{0,810}};
    return {{0,0}};
}
FVector FFreightSite::Pad(int Index) const
{
    const FVector2D C=Index==0?FVector2D::ZeroVector:Berths()[Index],H=PadHalf(*this);
    const FVector P=At(C.X,C.Y),U=P.GetSafeNormal();
    double Rise=0.;
    for(double X:{-H.X,0.,H.X}) for(double Y:{-H.Y,0.,H.Y})
        Rise=FMath::Max(Rise,(At(C.X+X,C.Y+Y)-P).Dot(U));
    return P+U*(Rise+12.);
}
FVector FFreightSite::Desk() const
{
    return Pad()+Frame.TransformVectorNoScale(FVector(2.2,Hub()?24.:10.,1.75)*100.);
}
FFreightSettings FFreightSettings::Read()
{
    FFreightSettings S;
    const TCHAR* Group=TEXT("MeridianFreight");
    GConfig->GetInt(Group,TEXT("Seed"),S.Seed,GGameIni);
    GConfig->GetInt(Group,TEXT("Hubs"),S.Hubs,GGameIni);
    GConfig->GetInt(Group,TEXT("Small"),S.Small,GGameIni);
    GConfig->GetInt(Group,TEXT("Medium"),S.Medium,GGameIni);
    GConfig->GetDouble(Group,TEXT("SeparationKm"),S.SeparationKm,GGameIni);
    GConfig->GetDouble(Group,TEXT("RegionSpacingKm"),S.RegionSpacingKm,GGameIni);
    S.Hubs=FMath::Clamp(S.Hubs,1,24); S.Small=FMath::Clamp(S.Small,0,2000); S.Medium=FMath::Clamp(S.Medium,0,1000);
    S.SeparationKm=FMath::Max(.25,S.SeparationKm); S.RegionSpacingKm=FMath::Max(20.,S.RegionSpacingKm);
    return S;
}
void FFreightGround::Read(UWorld* W)
{
    *this=FFreightGround();
    Protected.Add(FVector::XAxisVector);
    for(TActorIterator<ASurveySettlement> It(W);It;++It) Protected.Add(It->GetActorLocation().GetSafeNormal());
    for(TActorIterator<ATargetPoint> It(W);It;++It) Protected.Add(It->GetActorLocation().GetSafeNormal());
    for(TActorIterator<ASurveyGeology> It(W);It;++It)
    {
        It->EnsurePopulated();
        for(const auto& Layer:It->GetBeds())
        {
            if(!Layer->GetStaticMesh() || Layer->GetCollisionEnabled()==ECollisionEnabled::NoCollision) continue;
            const FName Bed=Layer->GetFName();
            for(int I=0;I<Layer->GetInstanceCount();++I)
            {
                FTransform T;
                if(!Layer->GetInstanceTransform(I,T,true)) continue;
                const FBoxSphereBounds B=Layer->GetStaticMesh()->GetBounds().TransformBy(T);
                int Id=Rocks.Add({B.Origin,B.SphereRadius,Bed});
                Bins.Add(Bin(B.Origin),Id);
                if(Bed!=TEXT("Blade") && (Bed!=TEXT("Talus") || I%9==0)) Exposures.Add(Id);
            }
        }
    }
    Exposures.Sort([this](int A,int B){
        const FVector& P=Rocks[A].Position; const FVector& Q=Rocks[B].Position;
        if(P.X!=Q.X)return P.X<Q.X;
        if(P.Y!=Q.Y)return P.Y<Q.Y;
        if(P.Z!=Q.Z)return P.Z<Q.Z;
        return Rocks[A].Bed.LexicalLess(Rocks[B].Bed);
    });
}
void FFreightGround::Nearby(FVector P,TArray<int>& Result) const
{
    const FIntVector C=Bin(P);
    for(int X=-1;X<=1;++X)for(int Y=-1;Y<=1;++Y)for(int Z=-1;Z<=1;++Z)
        Bins.MultiFind(C+FIntVector(X,Y,Z),Result);
}
bool FreightCatalog::Validate(FFreightSite& S,const FFreightGround& Ground)
{
    const FVector2D H=S.HalfExtent();
    // A 32 km municipal reserve encloses the airport, full express route, city and Quarry 04.
    for(int I=0;I<Ground.Protected.Num();++I)
        if(DistanceKm(S.Up,Ground.Protected[I])<(I==0?32.:4.)+H.Size()*.001+1.) return false;
    S.MaxGrade=S.PadGrade=0.; S.ApproachMargin=DBL_MAX;
    const int Steps=S.Hub()?12:4;
    for(int X=0;X<=Steps;++X)for(int Y=0;Y<=Steps;++Y)
    {
        const double G=Grade(S.At(H.X*(2.*X/Steps-1.),H.Y*(2.*Y/Steps-1.)));
        S.MaxGrade=FMath::Max(S.MaxGrade,G);
    }
    if(S.MaxGrade>(S.Hub()?2.5:5.)) return false;
    TArray<int> Nearby;
    Ground.Nearby(S.Frame.GetLocation(),Nearby);
    for(int Id:Nearby)
    {
        const auto& Rock=Ground.Rocks[Id];
        const FVector L=S.Frame.InverseTransformPosition(Rock.Position)*.01;
        if(!S.Hub() && FVector2D(L.X-S.FaceX(),L.Y).Size()<18.)continue;
        const double Buffer=Rock.Radius*.01+2.;
        if(FMath::Abs(L.X)<H.X+Buffer && FMath::Abs(L.Y)<H.Y+Buffer) return false;
        for(FVector2D B:S.Berths())
            if(L.X<B.X && L.X>B.X-360.-Buffer && FMath::Abs(L.Y-B.Y)<13.+Buffer) return false;
    }
    int I=0;
    for(FVector2D B:S.Berths())
    {
        const FVector Deck=S.Pad(I++),U=Deck.GetSafeNormal();
        const FVector2D Half=PadHalf(S);
        for(double X:{-Half.X,0.,Half.X}) for(double Y:{-Half.Y,0.,Half.Y})
            S.PadGrade=FMath::Max(S.PadGrade,Grade(S.At(B.X+X,B.Y+Y)));
        // The 19 x 5.84 m hull enters along -X. Sample both wing edges and centre below a 6% glide path.
        for(int D=20;D<=360;D+=10) for(double W:{-12.,0.,12.})
        {
            const FVector P=S.At(B.X-D,B.Y+W);
            S.ApproachMargin=FMath::Min(S.ApproachMargin,(Deck-P).Dot(U)*.01+D*.06);
        }
    }
    return S.PadGrade<=1.6 && S.ApproachMargin>=.65;
}
TArray<FFreightSite> FreightCatalog::Generate(const FFreightSettings& C,const FFreightGround& Ground)
{
    TArray<FFreightSite> Sites,Hubs;
    const FVector Anchors[]={FVector(1,.044,-.014),FVector(1,1,-.25),FVector(-.77,.61,.27),
        FVector(-.5,-.85,-.18),FVector(.08,-.21,.98),FVector(-.15,.08,-.99)};
    auto Place=[&](FFreightSite& S,FVector N,double Az){
        S.Up=N.GetSafeNormal(); S.Azimuth=Az;
        S.Frame=FTransform(FRotationMatrix::MakeFromZX(S.Up,Offset(S.Up,FMath::DegreesToRadians(Az),PI/2)).ToQuat(),Surface(S.Up));
        for(const auto& Other:Sites){
            const double Min=S.Hub()?C.RegionSpacingKm:C.SeparationKm;
            if(DistanceKm(S.Up,Other.Up)<FMath::Max(Min,(S.HalfExtent().Size()+Other.HalfExtent().Size())*.001+.4)) return false;
        }
        return Validate(S,Ground);
    };
    for(int Region=0;Region<C.Hubs;++Region)
    {
        FRandomStream Rng(C.Seed+Region*11939);
        FFreightSite S; S.Region=Region; S.Scale=EFreightScale::Hub;
        S.Code=FString::Printf(TEXT("RF-%02d"),Region+1);
        S.Name=FString(Regions[Region%6])+TEXT(" Freight Exchange"); S.Commodity=TEXT("Mixed freight");
        S.Evidence=TEXT("Surveyed level yard"); S.Variant=Rng.RandRange(0,999);
        for(int A=0;A<512;++A)
        {
            FVector N=Annulus(Rng,Region<6?Anchors[Region].GetSafeNormal():FVector::UpVector,0.,
                Region>=6?PI*R*1.e-5:Region==0?12.:Region==1?1.:80.);
            if(Place(S,N,Rng.FRand()*360.)){Sites.Add(S);Hubs.Add(S);break;}
        }
    }
    for(const auto& Hub:Hubs)
    {
        FRandomStream DistrictRng(C.Seed+Hub.Region*9091);
        TArray<FVector> Districts={Hub.Up};
        double Az=DistrictRng.FRand()*2.*PI;
        for(int D=1;D<4;++D)
            Districts.Add(Offset(Hub.Up,Az+D*2.*PI/3.,DistrictRng.FRandRange(110.,220.)*1.e5/R));
        // Vesper serves the near rim of the impact basin authored by SurveyGeology.
        const FVector Basin=FVector(.89,.42,-.17).GetSafeNormal();
        if(Hub.Region==1)
            Districts[2]=Offset(Basin,FMath::DegreesToRadians(Bearing(Basin,Hub.Up)),FMath::Atan(.18));
        if(Hub.Region==0)Districts[3]=FVector(1,.34,.09).GetSafeNormal();
        for(int Kind=0;Kind<2;++Kind)
        {
            const int Total=Kind==0?C.Small:C.Medium;
            for(int J=0;J<Total/C.Hubs+(Hub.Region<Total%C.Hubs);++J)
            {
                uint32 Seed=uint32(C.Seed)+uint32(Hub.Region)*11939u+uint32(J)*7117u+uint32(Kind)*800011u;
                if(J){Seed^=Seed>>16;Seed*=0x7feb352du;Seed^=Seed>>15;Seed*=0x846ca68bu;Seed^=Seed>>16;}
                FRandomStream Rng{static_cast<int32>(Seed)};
                FFreightSite S; S.Region=Hub.Region; S.Scale=Kind==0?EFreightScale::Small:EFreightScale::Medium;
                S.Serial=J+1;S.District=J%4+1;S.Variant=Rng.RandRange(0,999);
                S.Code=FString::Printf(TEXT("R%02d-D%d-%c%03d"),S.Region+1,S.District,Kind==0?'S':'M',S.Serial);
                S.Name=FString(Regions[S.Region%6])+FString::Printf(TEXT(" %s %02d"),Kind==0?TEXT("Claim"):TEXT("Works"),J+1);
                for(int A=0;A<256;++A)
                {
                    const bool Local=J==0;
                    FVector Pick=Annulus(Rng,Districts[S.District-1],Local?C.SeparationKm+.5:5.,Local?C.SeparationKm+4.:58.);
                    int Closest=INDEX_NONE;
                    double Best=FMath::Square((Local?1.:40.)*1.e5);
                    const FVector SurfacePointForSearch=Pick*R;
                    if(A<28)for(int Id:Ground.Exposures)
                    {
                        const double Dist=FVector::DistSquared(SurfacePointForSearch,Ground.Rocks[Id].Position);
                        if(Dist<Best){Best=Dist;Closest=Id;}
                    }
                    if(!Local && A<16 && Closest==INDEX_NONE)continue;
                    double Direction=Bearing(Hub.Up,Pick);
                    if(Closest!=INDEX_NONE)
                    {
                        const auto& Rock=Ground.Rocks[Closest];
                        Direction=Bearing(Hub.Up,Rock.Position);
                        Pick=Offset(Rock.Position.GetSafeNormal(),FMath::DegreesToRadians(Direction)+PI,S.FaceX()*100./R);
                        S.Commodity=Rock.Bed==TEXT("Talus")?TEXT("Colluvial aggregate"):Rock.Bed==TEXT("BrokenSlab")?TEXT("Fractured slabs"):TEXT("Basalt blocks");
                        if(Rock.Bed==TEXT("BrokenSlab") && FMath::Abs(DistanceKm(Pick,Basin)-270.)<32.)
                            S.Commodity=TEXT("Basin ejecta");
                        S.Evidence=Rock.Bed.ToString();
                    }else{
                        const double G=Grade(Surface(Pick));
                        S.Commodity=G>.55?TEXT("Slope aggregate"):TEXT("Regolith core");
                        S.Evidence=G>.55?TEXT("Surveyed slope"):TEXT("Low-gradient surface");
                    }
                    if(Place(S,Pick,Direction)){Sites.Add(S);break;}
                }
            }
        }
    }
    if(Sites.Num()!=C.Hubs+C.Small+C.Medium)
        UE_LOG(LogTemp,Warning,TEXT("Freight: placed %d of %d requested sites; check spacing and reserve limits."),Sites.Num(),C.Hubs+C.Small+C.Medium);
    return Sites;
}
