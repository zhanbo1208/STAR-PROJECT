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
FVector2D FFreightSite::BerthHalfExtent() const
{
    return Hub()?FVector2D(46.,30.):Scale==EFreightScale::Medium?FVector2D(31.,18.):FVector2D(21.,14.5);
}
FVector FFreightSite::Pad(int Index) const
{
    const FVector2D C=Index==0?FVector2D::ZeroVector:Berths()[Index],H=BerthHalfExtent();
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
        const FVector2D Half=S.BerthHalfExtent();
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
namespace
{
FVector FibonacciCell(int Index,int Count)
{
    const double Z=1.-2.*(Index+.5)/Count;
    const double Angle=Index*PI*(3.-FMath::Sqrt(5.));
    const double Ring=FMath::Sqrt(1.-Z*Z);
    return {Ring*FMath::Cos(Angle),Ring*FMath::Sin(Angle),Z};
}

int RegionalCount(int Total,int Region,int Hubs)
{
    return Total/Hubs+(Region<Total%Hubs);
}

// Exact capacitated assignment. When a preferred hub is full, an existing mine
// can move to an adjacent region as part of a chain. Squared great-circle angle
// penalizes long hauls. Every augmentation keeps the previous cells assigned.
TArray<TArray<int>> AssignRegions(const TArray<FVector>& Cells,const TArray<int>& Centers,
    const FFreightSettings& C)
{
    const int H=Centers.Num();
    TArray<TArray<int>> Assigned;
    Assigned.SetNum(H);
    TArray<int> Capacity;
    for(int I=0;I<H;++I)Capacity.Add(RegionalCount(C.Small,I,H)+RegionalCount(C.Medium,I,H));
    TArray<double> Cost;
    Cost.SetNumUninitialized(Cells.Num()*H);
    for(int K=0;K<Cells.Num();++K)for(int I=0;I<H;++I)
        Cost[K*H+I]=FMath::Square(FMath::Acos(FMath::Clamp(Cells[K].Dot(Cells[Centers[I]]),-1.,1.)));
    struct FMove {double Extra=DBL_MAX;int Cell=INDEX_NONE;};
    for(int NewCell=0;NewCell<Cells.Num();++NewCell)
    {
        if(Centers.Contains(NewCell))continue;
        TArray<FMove> Edges;
        Edges.SetNum(H*H);
        for(int A=0;A<H;++A)for(int Cell:Assigned[A])for(int B=0;B<H;++B)
        {
            if(A==B)continue;
            const double Extra=Cost[Cell*H+B]-Cost[Cell*H+A];
            auto& Edge=Edges[A*H+B];
            if(Extra<Edge.Extra)Edge={Extra,Cell};
        }
        TArray<double> Distance;TArray<int> Parent;
        Parent.Init(INDEX_NONE,H);
        for(int I=0;I<H;++I)Distance.Add(Cost[NewCell*H+I]);
        for(int Pass=1;Pass<H;++Pass)
        {
            bool Changed=false;
            for(int A=0;A<H;++A)for(int B=0;B<H;++B)
            {
                const auto& Edge=Edges[A*H+B];
                if(Edge.Cell!=INDEX_NONE && Distance[A]+Edge.Extra<Distance[B]-1.e-12)
                {
                    Distance[B]=Distance[A]+Edge.Extra;Parent[B]=A;Changed=true;
                }
            }
            if(!Changed)break;
        }
        int Free=INDEX_NONE;
        for(int I=0;I<H;++I)
            if(Assigned[I].Num()<Capacity[I] && (Free==INDEX_NONE || Distance[I]<Distance[Free]))Free=I;
        while(Parent[Free]!=INDEX_NONE)
        {
            const int A=Parent[Free],Move=Edges[A*H+Free].Cell;
            Assigned[A].RemoveSingle(Move);Assigned[Free].Add(Move);Free=A;
        }
        Assigned[Free].Add(NewCell);
    }
    return Assigned;
}
}
TArray<FFreightSite> FreightCatalog::Generate(const FFreightSettings& C,const FFreightGround& Ground)
{
    const int Count=C.Hubs+C.Small+C.Medium;
    const double CellKm=R*1.e-5*FMath::Sqrt(4.*PI/Count);
    FRandomStream Layout(C.Seed);
    const FQuat Spin(FVector::UpVector,Layout.FRandRange(-PI,PI));
    const FQuat Tilt(FVector::YAxisVector,Layout.FRandRange(-.16f,.16f));
    const FQuat Rotation=Tilt*Spin;
    TArray<FVector> Cells;
    for(int I=0;I<Count;++I)Cells.Add(Rotation.RotateVector(FibonacciCell(I,Count)));
    TArray<int> Centers;
    const FVector Cardinal[]={FVector::XAxisVector,FVector::YAxisVector,-FVector::XAxisVector,
        -FVector::YAxisVector,FVector::UpVector,-FVector::UpVector};
    for(int Rg=0;Rg<C.Hubs;++Rg)
    {
        const FVector Anchor=Tilt.RotateVector(C.Hubs==6?Cardinal[Rg]:FibonacciCell(Rg,C.Hubs));
        int Chosen=INDEX_NONE;
        for(int I=0;I<Count;++I)
            if(!Centers.Contains(I) && (Chosen==INDEX_NONE || Cells[I].Dot(Anchor)>Cells[Chosen].Dot(Anchor)))Chosen=I;
        Centers.Add(Chosen);
    }
    TArray<TArray<int>> RegionalCells=AssignRegions(Cells,Centers,C);
    TArray<FFreightSite> Sites;
    auto Place=[&](FFreightSite& S,FVector Up,double Az){
        S.Up=Up.GetSafeNormal();S.Azimuth=FMath::Fmod(Az+360.,360.);
        S.Frame=FTransform(FRotationMatrix::MakeFromZX(S.Up,Offset(S.Up,FMath::DegreesToRadians(S.Azimuth),PI/2)).ToQuat(),Surface(S.Up));
        for(const auto& Other:Sites)
        {
            const double Minimum=S.Hub() && Other.Hub()?FMath::Max(C.RegionSpacingKm,C.SeparationKm):C.SeparationKm;
            if(DistanceKm(S.Up,Other.Up)<FMath::Max(Minimum,(S.HalfExtent().Size()+Other.HalfExtent().Size())*.001+.4))return false;
        }
        return Validate(S,Ground);
    };
    TArray<int> HubIndex;
    for(int Rg=0;Rg<C.Hubs;++Rg)
    {
        FRandomStream Rng(uint32(C.Seed)+uint32(Rg)*11939u);
        FFreightSite S;S.Region=Rg;S.Scale=EFreightScale::Hub;
        S.Code=FString::Printf(TEXT("RF-%02d"),Rg+1);
        S.Name=FString(Regions[Rg%6])+TEXT(" Freight Exchange");
        S.Commodity=TEXT("Mixed freight");S.Evidence=TEXT("Surveyed level yard");S.Variant=Rng.RandRange(0,999);
        HubIndex.Add(INDEX_NONE);
        const FVector Cell=Cells[Centers[Rg]];
        for(int A=0;A<256;++A)
        {
            const FVector Pick=A==0?Cell:Annulus(Rng,Cell,0.,CellKm*(A<48?.09:.22));
            if(Place(S,Pick,Rng.FRand()*360.)){HubIndex[Rg]=Sites.Add(S);break;}
        }
    }
    for(int Rg=0;Rg<C.Hubs;++Rg)
    {
        if(HubIndex[Rg]==INDEX_NONE)continue;
        const FVector Hub=Sites[HubIndex[Rg]].Up;
        const int Small=RegionalCount(C.Small,Rg,C.Hubs),Medium=RegionalCount(C.Medium,Rg,C.Hubs);
        auto& Ordered=RegionalCells[Rg];
        Ordered.Sort([&](int A,int B){return Bearing(Hub,Cells[A])<Bearing(Hub,Cells[B]);});
        TArray<int> Dest[2];Dest[0].SetNum(Small);Dest[1].SetNum(Medium);
        int Start=0;
        for(int D=0;D<4;++D)
        {
            const int SCount=RegionalCount(Small,D,4),MCount=RegionalCount(Medium,D,4),Size=SCount+MCount;
            TArray<int> District;
            for(int K=0;K<Size;++K) District.Add(Ordered[Start++]);
            District.Sort([&](int A,int B){return Hub.Dot(Cells[A])>Hub.Dot(Cells[B]);});
            int SmallSlot=0,MediumSlot=0;
            for(int K=0;K<Size;++K)
            {
                const bool IsMedium=MediumSlot<MCount && K==(2*MediumSlot+1)*Size/(2*MCount);
                if(IsMedium)Dest[1][D+4*MediumSlot++]=District[K];
                else Dest[0][D+4*SmallSlot++]=District[K];
            }
        }
        for(int Kind=0;Kind<2;++Kind)for(int J=0;J<Dest[Kind].Num();++J)
        {
            const FVector Cell=Cells[Dest[Kind][J]];
            FRandomStream Rng(uint32(C.Seed)+uint32(Rg)*11939u+uint32(J)*7117u+uint32(Kind)*800011u);
            FFreightSite S;S.Region=Rg;S.Scale=Kind==0?EFreightScale::Small:EFreightScale::Medium;
            S.Serial=J+1;S.District=J%4+1;S.Variant=Rng.RandRange(0,999);
            S.Code=FString::Printf(TEXT("R%02d-D%d-%c%03d"),Rg+1,S.District,Kind==0?'S':'M',S.Serial);
            S.Name=FString(Regions[Rg%6])+FString::Printf(TEXT(" %s %02d"),Kind==0?TEXT("Claim"):TEXT("Works"),J+1);
            struct FExposure {int Index;double Score;};
            TArray<FExposure> Nearby;
            const double Limit=FMath::Cos(FMath::Min(65.,.145*CellKm)*1.e5/R);
            for(int Id:Ground.Exposures)
            {
                const double Score=Cell.Dot(Ground.Rocks[Id].Position.GetSafeNormal());
                if(Score>=Limit)Nearby.Add({Id,Score});
            }
            Nearby.StableSort([](const FExposure& A,const FExposure& B){return A.Score>B.Score;});
            bool Placed=false;
            for(int I=0;I<FMath::Min(24,Nearby.Num()) && !Placed;++I)
            {
                const auto& Rock=Ground.Rocks[Nearby[I].Index];const FVector Mineral=Rock.Position.GetSafeNormal();
                S.Commodity=Rock.Bed==TEXT("Talus")?TEXT("Colluvial aggregate"):Rock.Bed==TEXT("BrokenSlab")?TEXT("Fractured slabs"):TEXT("Basalt blocks");
                if(Rock.Bed==TEXT("BrokenSlab") && FMath::Abs(DistanceKm(Mineral,FVector(.89,.42,-.17))-270.)<32.)S.Commodity=TEXT("Basin ejecta");
                S.Evidence=Rock.Bed.ToString();
                for(int Turn=0;Turn<4 && !Placed;++Turn)
                {
                    const double Az=Bearing(Mineral,Hub)+180.+90.*Turn;
                    Placed=Place(S,Offset(Mineral,FMath::DegreesToRadians(Az)+PI,S.FaceX()*100./R),Az);
                }
            }
            for(int A=0;A<256 && !Placed;++A)
            {
                const FVector Pick=A==0?Cell:Annulus(Rng,Cell,0.,CellKm*(A<48?.09:.22));
                const bool Slope=Grade(Surface(Pick))>.55;
                S.Commodity=Slope?TEXT("Slope aggregate"):TEXT("Regolith core");
                S.Evidence=Slope?TEXT("Surveyed slope"):TEXT("Low-gradient surface");
                Placed=Place(S,Pick,Bearing(Pick,Hub)+180.);
            }
            if(Placed)Sites.Add(S);
        }
    }
    if(Sites.Num()!=Count)
        UE_LOG(LogTemp,Warning,TEXT("Freight: placed %d of %d requested sites; check spacing and reserve limits."),Sites.Num(),Count);
    return Sites;
}
