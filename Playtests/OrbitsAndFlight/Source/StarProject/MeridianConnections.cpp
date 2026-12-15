// Service connections measured from the same tangent point as Meridian Express.
#include "CivilArchitecture.h"
#include "SurveyPort.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace MeridianConnections
{
struct FStation
{
    FVector2D Centre;
    double HalfWidth=0.;
};

struct FSurface
{
    TArray<FVector> Vertices,Normals;
    TArray<FVector2D> UV,Profile;
    TArray<FProcMeshTangent> Tangents;
    TArray<int32> Indices;
    FVector Origin=FVector::ZeroVector;

    void Strip(const FStation& Sample,FVector2D Direction,double Chainage,double ZOffset,bool bJoin,
        TFunctionRef<double(double,double)> Ground)
    {
        constexpr int Columns=5;
        const FVector2D Right(-Direction.Y,Direction.X);
        const double W=Sample.HalfWidth;
        const int Start=Vertices.Num();
        for(int C=0;C<Columns;++C)
        {
            const double Y=(.5*C-1.)*W;
            const FVector2D At=Sample.Centre+Right*Y;
            const double Crown=.021*(1.-FMath::Abs(Y/W));
            const double Z=Ground(At.X,At.Y)+ZOffset+Crown;
            auto SlopeAt=[&](const FVector2D& Axis){
                return (Ground(At.X+2.*Axis.X,At.Y+2.*Axis.Y)-Ground(At.X-2.*Axis.X,At.Y-2.*Axis.Y))*.25;
            };
            const FVector Forward(Direction,SlopeAt(Direction));
            const FVector Across(Right,SlopeAt(Right)-.021*FMath::Sign(Y)/W);
            Vertices.Add((FVector(At,Z)-Origin)*100.);
            Normals.Add(FVector::CrossProduct(Forward,Across).GetSafeNormal());
            Tangents.Emplace(Forward.GetSafeNormal(),false);
            UV.Emplace(Chainage,Y);
            Profile.Emplace(W,ZOffset);
            if(C==0 || !bJoin)continue;
            const int A=Start+C-Columns-1;
            Indices.Append({A,A+Columns+1,A+Columns,A,A+1,A+Columns+1});
        }
    }

    void Install(ASurveyPort& Port,UMaterialInterface& Material,int32 Index)
    {
        if(Indices.IsEmpty())return;
        auto* Road=NewObject<UProceduralMeshComponent>(&Port,*FString::Printf(TEXT("ValleyHighway%02d"),Index));
        Road->SetupAttachment(Port.GetRootComponent());
        Road->SetMobility(EComponentMobility::Static);
        Road->SetRelativeLocation(Origin*100.);
        Road->SetCanEverAffectNavigation(false);
        Road->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Road->SetCastShadow(false);
        Road->ComponentTags.Add(TEXT("ValleyWearingCourse"));
        Road->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,Profile,{},{},{},Tangents,false);
        Road->SetMaterial(0,&Material);
        Port.AddInstanceComponent(Road);
        Road->RegisterComponent();
    }
};

using FPlacement=TFunctionRef<void(FName,FVector,FVector,FQuat)>;
using FDatum=TFunctionRef<double(double,double)>;

// Both facilities and the recovery works front the existing southern road.
// The clear radius includes the removable marker posts either side of a turn.
struct FTurn
{
    double East;
    double Width;
    double Depth;
    FName Yard;
};
static TConstArrayView<FTurn> Turns()
{
    static const FTurn Service[]={
        {750.,64.,42.,TEXT("SideLanding")},
        {1088.,57.,42.,TEXT("PressureLoop")},
        {8500.,57.,42.,TEXT("PressureLoop")},
        {8708.,72.,48.,TEXT("BasinManifold")}};
    return MakeArrayView(Service);
}
static void Loadings(const TArray<FStation>& Line,FDatum Ground,FPlacement Place)
{
    double MaximumGrade=0.,MaxLift=0.;
    for(const FTurn& Turn:Turns())
    {
        int32 Best=1;
        for(int32 I=2;I<Line.Num()-1;++I)
            if(FMath::Abs(Line[I].Centre.X-Turn.East)<FMath::Abs(Line[Best].Centre.X-Turn.East))Best=I;
        const FVector2D X=(Line[Best+1].Centre-Line[Best-1].Centre).GetSafeNormal();
        const FVector2D Y(-X.Y,X.X);
        const FVector2D Point=Line[Best].Centre;
        const double Inset=Line[Best].HalfWidth+22.;
        const FVector2D Pad=Point-Y*(Inset+Turn.Depth*.5);
        double Floor=-DBL_MAX,Low=DBL_MAX;
        for(int A=-4;A<=4;++A)for(int B=-2;B<=2;++B)
        {
            const FVector2D Q=Pad+X*(Turn.Width*A*.125)+Y*(Turn.Depth*B*.25);
            const double Grade=Ground(Q.X,Q.Y);
            Floor=FMath::Max(Floor,Grade+.077);
            Low=FMath::Min(Low,Grade);
        }
        const FVector2D Junction=Point-Y*(Line[Best].HalfWidth-.13);
        const FVector Begin(Junction,Ground(Junction.X,Junction.Y)+.077);
        const FVector End(Point-Y*(Inset+.175),Floor+.007);
        const FVector Slope=End-Begin;
        Place(Turn.Yard,FVector(Pad,Floor),FVector::OneVector,
            FRotationMatrix::MakeFromXZ(FVector(X,0.),FVector::ZAxisVector).ToQuat());
        Place(TEXT("LoopThroat"),(Begin+End)*.5,FVector(Slope.Size()/20.,1.,1.),
            FRotationMatrix::MakeFromXZ(Slope,FVector::ZAxisVector).ToQuat());
        MaximumGrade=FMath::Max(MaximumGrade,FMath::Abs(Slope.Z)/Slope.Size2D());
        MaxLift=FMath::Max(MaxLift,Floor-Low);
    }
    UE_LOG(LogTemp,Display,TEXT("District four road aprons. Worst ramp grade %.3f percent, wall takes %.3f m"),MaximumGrade*100.,MaxLift);
}

void Outwash(FDatum Ground,FPlacement Place)
{
    TArray<FString> Rows;
    const FString Path=FPaths::ProjectContentDir()/TEXT("SurveyData/MeridianBanks.csv");
    if(!FFileHelper::LoadFileToStringArray(Rows,*Path))
    {
        UE_LOG(LogTemp,Error,TEXT("No Meridian bank survey"));
        return;
    }
    const TSet<FName> Models={TEXT("ValleyScarp"),TEXT("WindShelf"),TEXT("WashRidge"),TEXT("CrushedToe"),
        TEXT("DarkParting"),TEXT("BraidedFan"),TEXT("OldDivide")};
    for(int I=1;I<Rows.Num();++I)
    {
        TArray<FString> Data;
        if(Rows[I].ParseIntoArray(Data,TEXT(","),false)!=7 || !Models.Contains(FName(*Data[0])))
        {
            UE_LOG(LogTemp,Error,TEXT("Bad exposure station %d"),I);
            return;
        }
        const FName Model(*Data[0]);
        auto V=[&](int C){return FCString::Atod(*Data[C]);};
        const double X=V(1),Y=V(2);
        const auto Bearing=FRotator(0.,V(3),0.).Quaternion();
        const FVector U=Bearing.GetAxisX(),W=Bearing.GetAxisY();
        const double Radius=Model==TEXT("OldDivide")?37.:Model==TEXT("DarkParting")?25.:
            Model==TEXT("BraidedFan")?19.:Model==TEXT("CrushedToe")?2.1:7.12;
        const double Width=Radius>10.?Radius*.352:1.71;
        auto Slope=[&](FVector Direction,double Span)
        {
            const FVector Step=Direction*Span;
            return (Ground(X+Step.X,Y+Step.Y)-Ground(X-Step.X,Y-Step.Y))/(2.*Span);
        };
        const auto Tangent=FRotationMatrix::MakeFromXY(U+FVector(0.,0.,Slope(U,Radius*V(4))),
            W+FVector(0.,0.,Slope(W,Width*V(5)))).ToQuat();
        const double Embed=Model==TEXT("OldDivide")?.74:Model==TEXT("DarkParting")?.432:
            Model==TEXT("BraidedFan")?.29:Model==TEXT("CrushedToe")?.008:Model==TEXT("ValleyScarp")?.131:.074;
        Place(Model,FVector(X,Y,Ground(X,Y)-Embed*V(6)),FVector(V(4),V(5),V(6)),Tangent);
    }
    UE_LOG(LogTemp,Display,TEXT("District %d measured exposures and spoil banks"),Rows.Num()-1);
}

void Conveyor(const TArray<FStation>& Stations,FDatum Ground,FPlacement Place)
{
    // Centre of each guide lies 12.7 m over the ground. Caps extend half a
    // metre beyond their bearing. Rollers slip inside the inlet of both lifts.
    FVector Previous(0.);
    for(int32 I=0;I<Stations.Num();++I)
    {
        const FVector2D XY=Stations[I].Centre;
        const FVector Foot(XY,Ground(XY.X,XY.Y));
        const int32 Last=Stations.Num()-1;
        const FVector Axis((Stations[FMath::Min(Last,I+1)].Centre-Stations[FMath::Max(0,I-1)].Centre).GetSafeNormal(),0.);
        FVector At=Foot+FVector(0.,0.,12.71);
        if(I==0 || I==Last)
        {
            const double Sense=I==0?-1.:1.;
            const FQuat Rotation=FRotationMatrix::MakeFromXZ(Axis*Sense,FVector::UpVector).ToQuat();
            Place(TEXT("SampleLift"),Foot,FVector::OneVector,Rotation);
            At-=Axis*Sense*14.9;
        }
        else
        {
            const FQuat Rotation=FRotationMatrix::MakeFromXZ(Axis,FVector::UpVector).ToQuat();
            Place(TEXT("FlaredBent"),At-FVector(0.,0.,.62),FVector::OneVector,Rotation);
        }
        if(I>0)
        {
            const FVector Along=At-Previous;
            const FQuat Slope=FRotationMatrix::MakeFromXZ(Along,FVector::UpVector).ToQuat();
            Place(TEXT("QuarryTube"),(At+Previous)*.5,FVector((Along.Size()+.085)/32.,1.,1.),Slope);
        }
        Previous=At;
    }
}
}

void CivilArchitecture::BuildConnections(ASurveyPort& Port,TFunctionRef<double(double,double)> Ground,
    TFunctionRef<void(FName,FVector,FVector,FQuat)> Place)
{
    using namespace MeridianConnections;
    Outwash(Ground,Place);
    TArray<FString> Lines;
    const FString Plan=FPaths::ProjectContentDir()/TEXT("SurveyData/MeridianConnections.csv");
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Survey/Fieldwork/M_BasinHighway"));
    if(!Material || !FFileHelper::LoadFileToStringArray(Lines,*Plan))
    {
        UE_LOG(LogTemp,Error,TEXT("Meridian service survey or highway material missing"));
        return;
    }
    TMap<int32,TArray<FStation>> Alignments;
    for(int32 I=1;I<Lines.Num();++I)
    {
        TArray<FString> Cells;
        if(Lines[I].ParseIntoArray(Cells,TEXT(","),false)!=4)
        {
            UE_LOG(LogTemp,Error,TEXT("Bad Meridian service survey row %d"),I+1);
            return;
        }
        const int32 Id=FCString::Atoi(*Cells[0]);
        const FVector2D Point(FCString::Atod(*Cells[1]),FCString::Atod(*Cells[2]));
        Alignments.FindOrAdd(Id).Add({Point,FCString::Atod(*Cells[3])});
    }
    int32 Section=0;
    FSurface Sides[4];
    for(const auto& Pair:Alignments)
    {
        const auto& Stations=Pair.Value;
        const int32 Count=Stations.Num();
        if(Count<2)continue;
        const int32 Id=Pair.Key;
        if(Id==5){Conveyor(Stations,Ground,Place);continue;}
        if(Id==2)Loadings(Stations,Ground,Place);
        const bool Depot=Id>10;
        const auto Start=Stations[0].Centre;
        const int Quadrant=(Start.X>ASurveyPort::CityStation?1:0)+(Start.Y>0.?2:0);
        auto& Apron=Sides[Quadrant];
        if(Depot && Apron.Vertices.IsEmpty())Apron.Origin=FVector(Start,0.);
        double Chainage=0.;
        constexpr int32 SectionSize=178;
        for(int32 First=0;First<Count-1;First+=SectionSize)
        {
            FSurface Piece;
            Piece.Origin=FVector(Stations[First].Centre,0.);
            FSurface& Wearing=Depot?Apron:Piece;
            const int32 Last=FMath::Min(First+SectionSize,Count-1);
            for(int32 I=First;I<=Last;++I)
            {
                const auto& S=Stations[I];
                if(I>First)Chainage+=FVector2D::Distance(S.Centre,Stations[I-1].Centre);
                const FVector2D Axis=(Stations[FMath::Min(Count-1,I+1)].Centre-
                    Stations[FMath::Max(0,I-1)].Centre).GetSafeNormal();
                Wearing.Strip(S,Axis,Chainage,Depot?.044:Id==4?.053:.073,I>First,Ground);
                if(Depot || I==First || I==Count-1)continue;
                const bool Lamp=I%11==2;
                if(!Lamp && I%6!=1)continue;
                const double Side=Lamp && (I/11)%2?-1.:1.;
                const FVector2D Offset=FVector2D(-Axis.Y,Axis.X)*(S.HalfWidth+(Lamp?1.4:.57));
                auto Post=[&](double Sign,bool bLight)
                {
                    if(Id==2 && Sign<0.)
                        for(const FTurn& Turn:Turns())if(FMath::Abs(Turn.East-S.Centre.X)<9.5)return;
                    const FVector2D At=S.Centre+Offset*Sign;
                    if(At.X<76. || At.X>21035.)return;
                    const FVector Origin(At,Ground(At.X,At.Y));
                    const FQuat Rotation=FRotationMatrix::MakeFromXZ(FVector(Axis*Sign,0.),FVector::UpVector).ToQuat();
                    Place(bLight?TEXT("RoadFeeder"):TEXT("RoadBend"),Origin,FVector::OneVector,Rotation);
                };
                Post(Side,Lamp);
                if(!Lamp)Post(-Side,false);
            }
            if(!Depot)Piece.Install(Port,*Material,Section++);
        }
    }
    for(auto& Side:Sides)Side.Install(Port,*Material,Section++);
    UE_LOG(LogTemp,Display,TEXT("Meridian service alignments %d, surfaced sections %d"),Alignments.Num(),Section);
}
