#include "SurveyRover.h"
#include "SurveyAtmosphereModel.h"
#include "SurveyTerrain.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr double FootClearance = 175.;
constexpr double MaximumSupportStep = 45.;
// Use the same surface and vessel-wall traces as pedestrians. The generic
// WorldDynamic trace also hits scene-scale background geometry at the port.
constexpr ECollisionChannel ObstacleChannels[] = {ECC_GameTraceChannel1, ECC_GameTraceChannel2};

double Ground(UWorld& World, const FVector& Around, const FCollisionQueryParams& Params)
{
    const FVector Up = Around.GetSafeNormal();
    const double Terrain = SurveyTerrain::GroundRadius(Up);
    const double Height = FMath::Max(Terrain, Around.Size());
    FHitResult Hit;
    if (World.LineTraceSingleByChannel(Hit, Up * (Height + 60.), Up * (Terrain - 3.),
        ECC_GameTraceChannel1, Params) && Hit.ImpactNormal.Dot(Up) > .6)
    {
        return FMath::Max(Terrain, Hit.ImpactPoint.Size());
    }
    return Terrain;
}

bool WalkingCapsuleBlocked(UWorld& World, const FVector& FromEye, const FVector& ToEye,
    const FCollisionQueryParams& Params)
{
    const FVector Up = ToEye.GetSafeNormal();
    const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Up);
    const auto Capsule = FCollisionShape::MakeCapsule(32.f, 75.f);
    constexpr double CapsuleBelowEye = 66.;
    const FVector End = ToEye - Up * CapsuleBelowEye;
    for (const ECollisionChannel Channel : {ECC_GameTraceChannel1, ECC_GameTraceChannel2})
    {
        if (World.OverlapBlockingTestByChannel(End, Rotation, Channel, Capsule, Params)) return true;
        if (!FromEye.Equals(ToEye, .01))
        {
            FHitResult Hit;
            const FVector Start = FromEye - FromEye.GetSafeNormal() * CapsuleBelowEye;
            if (World.SweepSingleByChannel(Hit, Start, End, Rotation, Channel, Capsule, Params)) return true;
        }
    }
    return false;
}
}

ASurveyRover::ASurveyRover()
{
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TR06"));
    SetRootComponent(Mesh);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
    Mesh->SetGenerateOverlapEvents(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/Survey/Rover/SM_TR06.SM_TR06"));
    if (Model.Succeeded()) Mesh->SetStaticMesh(Model.Object);
}

bool ASurveyRover::SupportPose(const FVector& Around, const FVector& Heading, const AActor& Pilot,
    FVector& Location, FQuat& Rotation) const
{
    const FVector Up = Around.GetSafeNormal();
    const FVector Forward = FVector::VectorPlaneProject(Heading, Up).GetSafeNormal();
    if (Forward.IsNearlyZero()) return false;
    const FVector Right = FVector::CrossProduct(Up, Forward);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TR06Support), false, this);
    Params.AddIgnoredActor(&Pilot);
    FVector Contact[2][2][2];
    for (int32 Axle = 0; Axle < 2; ++Axle)
    {
        for (int32 Side = 0; Side < 2; ++Side)
        {
            for (int32 Pad = 0; Pad < 2; ++Pad)
            {
                const FVector Sample = Around + Forward * ((Axle ? 157. : -157.) + (Pad ? 36. : -36.))
                    + Right * (Side ? 141. : -141.);
                Contact[Axle][Side][Pad] = Sample.GetSafeNormal() * Ground(*GetWorld(), Sample, Params);
            }
        }
    }
    FVector Along = FVector::ZeroVector, Across = FVector::ZeroVector;
    for (int32 Side = 0; Side < 2; ++Side)
        for (int32 Pad = 0; Pad < 2; ++Pad)
            Along += Contact[1][Side][Pad] - Contact[0][Side][Pad];
    for (int32 Axle = 0; Axle < 2; ++Axle)
        for (int32 Pad = 0; Pad < 2; ++Pad)
            Across += Contact[Axle][1][Pad] - Contact[Axle][0][Pad];
    const FVector Normal = FVector::CrossProduct(Along, Across).GetSafeNormal();
    const double Alignment = Normal.Dot(Up);
    if (Alignment < FMath::Cos(FMath::DegreesToRadians(24.))) return false;
    double Lowest = DBL_MAX, Highest = -DBL_MAX;
    for (const auto& Axle : Contact)
    {
        for (const auto& Side : Axle)
        {
            for (const FVector& Pad : Side)
            {
                const double Lift = (Pad - Around).Dot(Normal) / Alignment;
                Lowest = FMath::Min(Lowest, Lift);
                Highest = FMath::Max(Highest, Lift);
            }
        }
    }
    if (Highest - Lowest > MaximumSupportStep) return false;
    Location = Around + Up * (Highest + 3.);
    Rotation = FRotationMatrix::MakeFromZX(Normal, Forward).ToQuat();
    return true;
}

bool ASurveyRover::Blocked(const FVector& Start, const FVector& End, const FQuat& Rotation,
    const AActor& Pilot) const
{
    FComponentQueryParams Params(SCENE_QUERY_STAT(TR06Sweep), this);
    Params.AddIgnoredActor(&Pilot);
    for (const ECollisionChannel Channel : ObstacleChannels)
    {
        TArray<FHitResult> Hits;
        if (!Start.Equals(End, .01) && GetWorld()->ComponentSweepMultiByChannel(Hits, Mesh, Start, End, Rotation, Channel, Params))
            return true;
        TArray<FOverlapResult> Overlaps;
        if (GetWorld()->ComponentOverlapMultiByChannel(Overlaps, Mesh, End, Rotation, Channel, Params))
            return true;
    }
    return false;
}

bool ASurveyRover::ParkNear(const FVector& GroundSpot, const FVector& Heading, const AActor& Pilot)
{
    if (!Mesh->GetStaticMesh()) return false;
    const FVector Up = GroundSpot.GetSafeNormal();
    const FVector Forward = FVector::VectorPlaneProject(Heading, Up).GetSafeNormal();
    const FVector Right = FVector::CrossProduct(Up, Forward);
    for (const double Ahead : {680., 960., 1300.})
    {
        for (const double Side : {0., 440., -440.})
        {
            const FVector Probe = GroundSpot + Forward * Ahead + Right * Side;
            FVector Location;
            FQuat Rotation;
            if (SupportPose(Probe, Forward, Pilot, Location, Rotation) &&
                !Blocked(Location, Location, Rotation, Pilot))
            {
                SetActorLocationAndRotation(Location, Rotation);
                return true;
            }
        }
    }
    return false;
}

bool ASurveyRover::CanBoard(const FVector& Eye, const AActor& Pilot) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(Eye);
    if (FMath::Abs(Local.X) > 160. || FMath::Abs(Local.Y) < 70. || FMath::Abs(Local.Y) > 355. ||
        Local.Z < 100. || Local.Z > 245.)
        return false;
    const double Side = Local.Y < 0. ? -1. : 1.;
    const FVector Sill = GetActorTransform().TransformPosition(FVector(-10., Side * 91., 145.));
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TR06Board), false, this);
    Params.AddIgnoredActor(&Pilot);
    for (const ECollisionChannel Channel : {ECC_GameTraceChannel1, ECC_GameTraceChannel2})
        if (GetWorld()->LineTraceTestByChannel(Eye, Sill, Channel, Params)) return false;
    return true;
}

bool ASurveyRover::FindExit(const AActor& Pilot, double PreferredSide, FVector& Eye) const
{
    if (FMath::Abs(Speed) > 35.) return false;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TR06Exit), false, this);
    Params.AddIgnoredActor(&Pilot);
    const FTransform Frame = GetActorTransform();
    for (const double Side : {PreferredSide, -PreferredSide})
    {
        const FVector Step = Frame.TransformPosition(FVector(-18., Side * 104., 144.));
        const FVector Probe = Frame.TransformPosition(FVector(-18., Side * 251., 0.));
        const double Radius = Ground(*GetWorld(), Probe, Params);
        if (FMath::Abs(Radius - Probe.Size()) > 60.) continue;
        const FVector Candidate = Probe.GetSafeNormal() * (Radius + FootClearance);
        if (!WalkingCapsuleBlocked(*GetWorld(), Step, Candidate, Params))
        {
            Eye = Candidate;
            return true;
        }
    }
    return false;
}

FVector ASurveyRover::DriverEye() const
{
    return GetActorTransform().TransformPosition(FVector(4., 0., 194.));
}

void ASurveyRover::Drive(double Throttle, double Steering, bool bBrake, float Dt, const AActor& Pilot)
{
    const double FrameTime = FMath::Clamp(double(Dt), 0., .1);
    if (FrameTime <= 0. || (Speed == 0. && (Throttle == 0. || bBrake) && Steering == 0.)) return;
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(FrameTime * 60.));
    const double Step = FrameTime / Steps;
    for (int32 Index = 0; Index < Steps; ++Index)
    {
        const FVector Start = GetActorLocation();
        const FVector Up = Start.GetSafeNormal();
        const double HeightM = (Start.Size() - SurveyTerrain::MeanRadius) * .01;
        const double Gravity = 100. * SurveyAtmosphere::GravityAtAltitude(SurveyAtmosphere::GetPlanet(0), HeightM);
        const double Target = bBrake ? 0. : Throttle * (Throttle >= 0. ? 1250. : 430.);
        const bool Opposite = Target * Speed < 0.;
        const double Rate = Gravity * (bBrake || Opposite ? .94 : FMath::IsNearlyZero(Target) ? .34 : .73);
        Speed = FMath::FInterpConstantTo(Speed, Opposite ? 0. : Target, Step, Rate);
        const double MaxYaw = FMath::Min(FMath::DegreesToRadians(48.), .62 * Gravity / FMath::Max(100., FMath::Abs(Speed)));
        const FVector Heading = FQuat(Up, Steering * MaxYaw * Step).RotateVector(GetActorForwardVector());
        const FVector Tangent = FVector::VectorPlaneProject(Heading, Up).GetSafeNormal();
        FVector End;
        FQuat Rotation;
        if (!SupportPose(Start + Tangent * (Speed * Step), Heading, Pilot, End, Rotation) ||
            FMath::Abs((End - Start).Dot(Up)) > MaximumSupportStep ||
            Blocked(Start, End, Rotation, Pilot))
        {
            Speed = 0.;
            return;
        }
        SetActorLocationAndRotation(End, Rotation);
    }
}
