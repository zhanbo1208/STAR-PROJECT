#include "SurveyFieldMap.h"
#include "SurveyMode.h"
#include "SurveyFreight.h"
#include "SurveyOrbitSystem.h"
#include "SurveyOrbitalStation.h"
#include "SurveyPort.h"
#include "SurveyRover.h"
#include "SurveySettlement.h"
#include "SurveyTerrain.h"
#include "SurveyVessel.h"
#include "GinkgoExchange.h"
#include "MeridianBerth.h"
#include "MeridianDistricts.h"
#include "StationCity.h"
#include "Camera/CameraComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"

bool FSurveyFieldMap::Visible(const ASurveyPawn& Pilot)
{
    return !Pilot.bFirstTick && !Pilot.Title && !Pilot.IsFlying() && !Pilot.IsDrivingRover() && !Pilot.NavigationPanel.IsValid();
}

double FSurveyFieldMap::TitleRetraction(double Now)
{
    // A station floor can change while the street name stays the same.
    // Coordinates, heading and the selected destination never restart the timer.
    if (LastPlace != Place || LastArea != Area || Now < ArrivalTime)
    {
        LastPlace = Place;
        LastArea = Area;
        ArrivalTime = Now;
    }
    constexpr double Hold = 5., Slide = .45;
    return FMath::SmoothStep(Hold, Hold + Slide, Now - ArrivalTime);
}

FVector2D FSurveyFieldMap::Local(const FVector& World) const
{
    return FVector2D(Frame.InverseTransformPosition(World)) * .01;
}

FVector2D FSurveyFieldMap::Project(FVector2D Point) const
{
    const FVector2D D = Point - Eye;
    return {D.Dot(Right) / Range, -D.Dot(Forward) / Range};
}

int FSurveyFieldMap::Bearing() const
{
    return FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(North.Dot(Right), North.Dot(Forward))) + 360.) % 360;
}

void FSurveyFieldMap::SetFrame(const FTransform& Transform, const FVector& World)
{
    Frame = Transform;
    Position = Frame.InverseTransformPosition(World) * .01;
    Eye = FVector2D(Position);
}

void FSurveyFieldMap::Block(FVector2D Centre, FVector2D Half, EFeature Kind)
{
    if (FMath::Abs(Centre.X - Eye.X) <= Half.X + Range && FMath::Abs(Centre.Y - Eye.Y) <= Half.Y + Range)
        Blocks.Add({Centre, Half, Kind});
}

void FSurveyFieldMap::Pin(FVector2D Point, ESymbol Kind, int Number)
{
    if ((Point - Eye).SizeSquared() < Range * Range) Pins.Add({Point, Kind, Number});
}

void FSurveyFieldMap::Update(const ASurveyPawn& Pilot)
{
    const FVector World = Pilot.GetActorLocation();
    Blocks.Reset();
    Lines.Reset();
    Pins.Reset();
    North = FVector2D::ZeroVector;
    if (Pilot.InCabin() && IsValid(Pilot.Ship))
    {
        SetFrame(Pilot.Ship->GetActorTransform(), World);
        Area = TEXT("Flight deck");
        Place = TEXT("Crew cabin");
        Range = 4.5;
        const auto& Layout = Pilot.Cabin();
        if (Pilot.IsSurveyLaunch())
        {
            Place = TEXT("Survey Launch");
            Block({1.35, 0}, {1.73, .53});
            Block({.875, .96}, {.29, .43});
        }
        else
        {
            Block({2.31, 0}, {1.01, Layout.Width(220.) * .01});
            Block({3.96, 0}, {.64, Layout.Width(425.) * .01});
            Block({2.2, -1.06}, {.36, .36});
        }
        Block(FVector2D(Layout.Seat) * .01, {.53, .4}, EFeature::Pad);
        Pin({Layout.DoorX * .01, Layout.Side * Layout.Sill * .01}, ESymbol::Stop);
    }
    else if (IsValid(Pilot.OrbitalStation) && (Pilot.StationRegion() != INDEX_NONE ||
        Pilot.OrbitalStation->GravityAt(World).Zone == ESurveyGravity::Dock))
        StationPlan(Pilot);
    else
        Surface(Pilot);

    // Use the optical axis, including a free look inside a moving cabin.
    const FVector View = Frame.InverseTransformVectorNoScale(Pilot.Camera->GetForwardVector());
    Forward = FVector2D(View).GetSafeNormal();
    if (Forward.IsNearlyZero()) Forward = FVector2D(Frame.InverseTransformVectorNoScale(Pilot.GetActorForwardVector())).GetSafeNormal();
    Right = {-Forward.Y, Forward.X};
}

void FSurveyFieldMap::Surface(const ASurveyPawn& Pilot)
{
    const FVector World = Pilot.GetActorLocation();
    const auto* System = Pilot.OrbitSystem.Get();
    const int Body = System ? System->NearestPlanet(World) : INDEX_NONE;
    const bool Home = !System || Body == System->Meridian();
    const FVector Offset = World - Pilot.PlanetCenterAt(World);
    const FVector Up = Offset.GetSafeNormal();
    FVector East = (FVector::ZAxisVector ^ Up).GetSafeNormal();
    if (East.IsNearlyZero()) East = FVector::YAxisVector;
    const FTransform Tangent(FRotationMatrix::MakeFromZX(Up, East).ToQuat(), World);
    SetFrame(Tangent, World);
    const FString Planet = System ? System->Orbits()[Body].Name : TEXT("Meridian");
    if (Pilot.GravityAt(World).Zone == ESurveyGravity::Space)
    {
        Area = Planet + TEXT(" orbit");
        Place = TEXT("Open space");
        Range = 150.;
        if (IsValid(Pilot.OrbitalStation)) Pin(Local(Pilot.OrbitalStation->GetActorLocation()), ESymbol::Stop);
    }
    else
    {
        Area.Reset();
        Place = Planet;
        Range = 320.;
        bool Landscape = Home;
        if (Home && IsValid(Pilot.Port) && FVector::DistSquared(World, Pilot.Port->GetActorLocation()) < FMath::Square(2200000.))
            Landscape = !PortPlan(Pilot);
        if (Home && IsValid(Pilot.Quarry) && FVector::DistSquared(World, Pilot.Quarry->ServicePoint()) < FMath::Square(28000.))
        {
            SetFrame(Pilot.Quarry->GetActorTransform(), World);
            Area = Planet;
            Place = TEXT("Quarry 04");
            Range = 52.;
            Block({0, .4}, {5., 4.});
            // The drill, feed and two silos flank the sample counter.
            Block({-17., 10.}, {2.6, 2.6}, EFeature::Building);
            for (double X : {8.9, 13.1}) Block({X, 9.}, {1.9, 1.9}, EFeature::Dome);
            Lines.Add({{-17., 11.2}, {11., 10.}, EFeature::Walkway});
            Pin(Local(Pilot.Quarry->ServicePoint()), ESymbol::Service);
        }
        if (Landscape && IsValid(Pilot.Freight))
        {
            const auto& Sites = Pilot.Freight->Sites();
            for (int I = 0; I < Sites.Num(); ++I)
            {
                const auto& Site = Sites[I];
                if (FVector::DistSquared(World, Site.Frame.GetLocation()) > FMath::Square(220000.)) continue;
                const FVector D = Site.Frame.InverseTransformPosition(World) * .01;
                const auto Extent = Site.HalfExtent();
                if (FMath::Abs(D.X) > Extent.X + 70. || FMath::Abs(D.Y) > Extent.Y + 70. || FMath::Abs(D.Z) > 150.) continue;
                SetFrame(Site.Frame, World);
                Landscape = false;
                Area = Planet + TEXT("   /   ") + Site.Code;
                Place = Site.Name;
                Range = Site.Hub() ? 1450. : 160.;
                Block({0, 0}, Extent);
                for (auto Berth : Site.Berths()) Block(Berth, Site.BerthHalfExtent(), EFeature::Pad);
                Pin(Local(Site.Desk()), ESymbol::Service);
                for (const auto& Room : Pilot.Freight->StationRooms(I))
                {
                    const FVector L = Room.Local(World);
                    if (L.X > 0. && L.X < Room.Depth() && FMath::Abs(L.Y) < 3. && L.Z > 0. && L.Z < 4.)
                    {
                        Area = Place;
                        Place = Room.Label;
                    }
                    Pin(Local(Room.Frame.GetLocation()), ESymbol::Stop);
                }
                break;
            }
        }
        if (Area.IsEmpty())
        {
            const double Lat = FMath::RadiansToDegrees(FMath::Asin(Up.Z));
            const double Lon = FMath::RadiansToDegrees(FMath::Atan2(Up.Y, Up.X));
            Coordinates = FString::Printf(TEXT("%.3f° %s    %.3f° %s"), FMath::Abs(Lat), Lat < 0 ? TEXT("S") : TEXT("N"),
                FMath::Abs(Lon), Lon < 0 ? TEXT("W") : TEXT("E"));
        }
        if (Landscape) Contours(World);
        North = FVector2D(Frame.InverseTransformVectorNoScale(Up ^ East)).GetSafeNormal();
        if (Home)
        {
            if (IsValid(Pilot.Rover) && FVector::DistSquared(World, Pilot.Rover->GetActorLocation()) < FMath::Square(Range * 110.))
                Pin(Local(Pilot.Rover->GetActorLocation()), ESymbol::Rover);
            for (const auto& Mark : Pilot.Marks)
            {
                if (Mark.Fix.Direction.Dot(Up) > .99999) Pin(Local(Mark.Fix.Resolve()), ESymbol::Mark);
            }
        }
    }
    if (IsValid(Pilot.Ship) && FVector::DistSquared(World, Pilot.ShipPosition()) < FMath::Square(Range * 110.))
        Pin(Local(Pilot.ShipPosition()), ESymbol::Vessel);
    if (IsValid(Pilot.ParkedShip) && Pilot.ParkedHangar != INDEX_NONE &&
        FVector::DistSquared(World, Pilot.ParkedShip->GetActorLocation()) < FMath::Square(Range * 110.))
        Pin(Local(Pilot.ParkedShip->GetActorLocation()), ESymbol::Vessel);
}

bool FSurveyFieldMap::PortPlan(const ASurveyPawn& Pilot)
{
    ASurveyPort* Port = Pilot.Port;
    if (CachedPort.Get() != Port)
    {
        CachedPort = Port;
        CityBases = FindObjectFast<UHierarchicalInstancedStaticMeshComponent>(Port, TEXT("Concrete"));
        Pads.Reset();
        for (int I = 0; I < Port->HangarCount; ++I)
            Pads.Add(Port->GetActorTransform().InverseTransformPosition(Port->PadPosition(I)) * .01);
        Street = Port->PromenadeRoute();
        Tracks.Reset();
        for (int I = 0; I <= Port->Spans; ++I) Tracks.Add(Port->RailPoint(I));
        Metro.Reset();
        TMap<FName, int> Terminals;
        for (int I = 0; I < Port->Stops().Num(); ++I)
        {
            const FName Network = Port->Stops()[I].Network;
            if (!Network.ToString().StartsWith(TEXT("Metro"))) continue;
            if (const int* Other = Terminals.Find(Network)) Metro.Add(Network, Port->MetroPath(*Other, I));
            else Terminals.Add(Network, I);
        }
    }
    const FVector World = Pilot.GetActorLocation();
    const FVector P = Port->GetActorTransform().InverseTransformPosition(World) * .01;
    const bool Airport = FMath::Abs(P.X) < 700. && FMath::Abs(P.Y - 135.) < 420. && FMath::Abs(P.Z - Pads[0].Z) < 150.;
    const bool Civic = (FVector2D(P) - FVector2D(Port->CityStation, 0.)).Size() < 5000.;
    if (!Airport && !Civic && !Pilot.IsOnExpress()) return false;
    SetFrame(Port->GetActorTransform(), World);
    Area = Airport ? TEXT("Meridian Spaceport") : TEXT("Civic Commons");
    Place = Airport ? TEXT("Airport terminal") : TEXT("Civic Commons");
    Range = Airport ? 212. : 395.;
    if (Pilot.IsOnExpress()) Range = 830.;
    for (int I = 1; I < Tracks.Num(); ++I)
        if ((Tracks[I] - P).SizeSquared2D() < FMath::Square(Range + 100.))
            Lines.Add({FVector2D(Tracks[I - 1]), FVector2D(Tracks[I]), EFeature::Rail});

    if (Airport)
    {
        if (P.Y < Pads[0].Y - 49. && FMath::Abs(P.X - Port->AirportStation) > 45.)
            Place = TEXT("South apron");
        const FVector2D Terminal(Tracks[0]);
        Block(Terminal + FVector2D(0, 58.75), {40, 45.25});
        Block(Terminal + FVector2D(0, 7), {25, 6});
        Pin(Terminal, ESymbol::Stop);
        for (int I = 0; I < Pads.Num(); ++I)
        {
            const FVector D = P - Pads[I];
            const FVector2D Centre(Pads[I]);
            Block(Centre, {59.2, 47.4}, EFeature::Pad);
            if (FMath::Abs(D.X) <= 61. && FMath::Abs(D.Y) <= 49.)
                Place = FString::Printf(TEXT("Hangar %02d"), I + 1);
            Pin(Centre, ESymbol::Number, I + 1);
            if (I == 1 || I == 7)
            {
                const auto Hall = (Centre + FVector2D(Pads[I + 3])) * .5;
                Block(Hall, {183., 12.});
                if (FMath::Abs(Eye.X - Hall.X) <= 183. && FMath::Abs(Eye.Y - Hall.Y) < 12.)
                    Place = I == 1 ? TEXT("West passenger hall") : TEXT("East passenger hall");
            }
        }
    }
    else if (Civic)
    {
        // Read the actual city podiums, including the gaps reserved for transit.
        if (const auto* Bases = CityBases.Get())
        {
            const FVector Half(Range + 50., Range + 50., 1200.);
            for (int Id : Bases->GetInstancesOverlappingBox(FBox((P - Half) * 100., (P + Half) * 100.), false))
            {
                FTransform Base;
                if (Bases->GetInstanceTransform(Id, Base) && FMath::IsNearlyEqual(Base.GetScale3D().Z, 6., .01))
                    Block(FVector2D(Base.GetLocation()) * .01, FVector2D(Base.GetScale3D()) * .5, EFeature::Building);
            }
        }
        const FVector Hall = Port->TradeHallLocal();
        const FVector Delta = P - Hall;
        const FVector2D Forum1 = FVector2D(Hall) + FVector2D(-405., -105.);
        const FVector2D Forum2 = FVector2D(Hall) + FVector2D(-405., 105.);
        Block({Port->CityStation, 78}, {58, 70});
        Block(FVector2D(Hall), {210, 210}, EFeature::Dome);
        Block(Forum1, {91., 91.}, EFeature::Dome);
        Block(Forum2, {96., 96.}, EFeature::Dome);
        Lines.Add({FVector2D(Hall) - FVector2D(0, 510), FVector2D(Hall), EFeature::Walkway});
        Pin(FVector2D(Tracks.Last()), ESymbol::Stop);
        if (Pilot.Exchange) Pin(Local(Pilot.Exchange->ServicePoint()), ESymbol::Service);
        if ((Eye - FVector2D(Port->CityStation, 78.)).Size() <= 125.) Place = TEXT("Civic Central");
        if (FMath::Abs(Delta.Z - 1.75) < 5.)
        {
            if ((Eye - Forum1).Size() < 91.) Place = TEXT("Forum 01");
            if ((Eye - Forum2).Size() < 96.) Place = TEXT("Forum 02");
            if (Delta.Size2D() < 210.) Place = TEXT("Meridian Exchange");
            if (FMath::Abs(Delta.X) < 12. && Delta.Y > -510. && Delta.Y <= -210.) Place = TEXT("Trade skywalk");
            if (Pilot.Exchange && FVector::Dist(World, Pilot.Exchange->ServicePoint()) < 4000.) Place = TEXT("Geological Exchange");
        }
        for (int I = 1; I < Street.Num(); ++I)
            Lines.Add({FVector2D(Street[I - 1]), FVector2D(Street[I]), EFeature::Walkway});
        if (Street.Num() > 5)
        {
            if ((P - Street[2]).Size() < 60.) Place = TEXT("Exhibition Square");
            if ((P - Street[Street.Num() - 3]).Size() < 60.) Place = TEXT("Assembly Garden");
        }
    }
    FName RailLine;
    double Nearest = Airport ? 9. : 36.;
    for (const auto& Stop : Port->Stops())
    {
        const FVector D = Stop.Local + FVector(0, 0, 1.75) - P;
        if (FMath::Abs(D.Z) > 4. || D.SizeSquared2D() > Range * Range) continue;
        const bool Rail = Metro.Contains(Stop.Network);
        Pin(FVector2D(Stop.Local), Rail ? ESymbol::Stop : ESymbol::Lift);
        if (Rail) RailLine = Stop.Network;
        if (D.Size2D() < Nearest)
        {
            Nearest = D.Size2D();
            Place = ASurveyPort::StopTitle(Stop);
        }
    }
    if (Pilot.IsOnExpress())
    {
        Area = TEXT("Meridian");
        Place = TEXT("Meridian Express");
    }
    else if (Pilot.LiftBank != INDEX_NONE) Place = TEXT("Passenger lift");
    else if (Port->Stops().IsValidIndex(Pilot.TravelTarget))
    {
        RailLine = Port->Stops()[Pilot.TravelTarget].Network;
        Place = Metro.Contains(RailLine) ? TEXT("District transit") : TEXT("Passenger lift");
    }
    else if (FVector::Dist(World, Port->StationExit(Civic)) < 2000.) Place = TEXT("Express platform");
    if (Area == Place) Area = TEXT("Meridian");
    if (const auto* Path = Metro.Find(RailLine))
        for (int I = 1; I < Path->Num(); ++I)
            Lines.Add({FVector2D((*Path)[I - 1]), FVector2D((*Path)[I]), EFeature::Rail});
    return true;
}

void FSurveyFieldMap::StationPlan(const ASurveyPawn& Pilot)
{
    const auto& Station = *Pilot.OrbitalStation;
    const int Region = Pilot.StationRegion();
    const FVector World = Pilot.GetActorLocation();
    Area = TEXT("Meridian Station");
    if (Region == INDEX_NONE)
    {
        using namespace MeridianStation;
        SetFrame(Station.GetActorTransform(), World);
        if (FMath::Abs(Position.Z - MeridianBerth::HubFloor) < 6.)
        {
            Place = TEXT("Axial hub");
            Range = 58.;
            Block({295., 121.}, {20., 5.});
            Pin({275., 120.}, ESymbol::Lift);
            for (int I = 0; I < MeridianBerth::PortCount; ++I)
            {
                const double X = MeridianBerth::PortX(I);
                Block({X, MeridianBerth::LobbyFaceY + MeridianBerth::PassageLength * .5}, {1.57, MeridianBerth::PassageLength * .5});
                Pin({X, MeridianBerth::CollarY}, ESymbol::Stop);
                if (Eye.Y > MeridianBerth::LobbyFaceY && FMath::Abs(Eye.X - X) < 2.) Place = MeridianBerth::PortName(I);
            }
            return;
        }
        Range = Eye.Y >= GalleryEntryY ? 190. : 82.;
        Place = Eye.Y >= GalleryEntryY ? TEXT("Dock 01") :
            Eye.X > PadCenterX + 12.5 ? TEXT("Central Hall") :
            Eye.Y >= ReceivingDoorY ? TEXT("Transfer gallery") : TEXT("Receiving 01");
        if (Station.AirlockZone(World) != INDEX_NONE) Place = TEXT("Dock 01 airlock");
        Block({PadCenterX, (410. + GalleryEntryY) * .5}, {DeckHalfWidth, (410. - GalleryEntryY) * .5});
        Block({PadCenterX, (ReceivingDoorY + GalleryEntryY) * .5}, {GalleryHalfWidth, (GalleryEntryY - ReceivingDoorY) * .5});
        Block({PadCenterX, 45.}, {ReceivingHalfWidth, 10.});
        Block({444.2, 50.4}, {21.7, 16.2});
        Block({420., 44.2}, {2.5, 1.9});
        Pin({PadCenterX, PadCenterY}, ESymbol::Stop);
        Pin(FVector2D(MeridianHabitat::Landing(MeridianHabitat::Dock).GetLocation()) * .01, ESymbol::Lift);
        Pin({PadCenterX, 40.6}, ESymbol::Service);
        return;
    }
    if (Region == 0)
    {
        SetFrame(Station.CarFrame(), World);
        Range = 5.;
        Place = TEXT("Transfer lift 01");
        Block({0, 0}, {MeridianHabitat::CarFront, 2.38});
        Pin({MeridianHabitat::CarFront, 0}, ESymbol::Stop);
        return;
    }
    const auto Wheel = Station.WheelFrame();
    if (Region == MeridianCity::PassengerRegion)
    {
        SetFrame(Station.City->TrainFrame(), World);
        Range = 13.;
        Place = TEXT("Crossline");
        Block({0, 0}, {2.12, 6.76});
        Pin({-2.12, 0}, ESymbol::Stop);
        return;
    }
    if (Pilot.WestCoach != INDEX_NONE)
    {
        SetFrame(Station.City->WestLine.Pose() * Wheel, World);
        Range = 26.;
        Place = TEXT("West Line");
        for (double Y : {GinkgoStreet::FirstCarY, GinkgoStreet::SecondCarY})
        {
            Block({GinkgoStreet::LocalRailX, Y}, {1.605, 7.78});
            for (double Side : {-1., 1.}) Pin({GinkgoStreet::SillStart, Y + Side * GinkgoStreet::DoorOffset}, ESymbol::Stop);
        }
        return;
    }

    const auto Platform = MeridianCity::RailFrame(Region - 1);
    const FVector Rail = Platform.InverseTransformPosition(Pilot.WheelEye) * .01;
    FVector Gallery;
    Area = Region == 1 ? TEXT("Meridian Station   /   A") : TEXT("Meridian Station   /   B");
    if (Region == 1 && (GinkgoExchange::Gallery(Pilot.WheelEye, Gallery) || GinkgoExchange::OnRamp(Rail)))
    {
        SetFrame(GinkgoStreet::LowerFrame() * Wheel, World);
        Place = TEXT("Transfer gallery");
        Range = 122.;
        const FVector2D Start(GinkgoStreet::LinkStart, GinkgoStreet::CrossingY);
        const FVector2D Bend(GinkgoStreet::LinkEnd + GinkgoStreet::LinkHalf, GinkgoStreet::CrossingY);
        Lines.Add({Start, Bend, EFeature::Walkway});
        Lines.Add({Bend, Local((Platform * Wheel).GetLocation()), EFeature::Walkway});
        Pin(Start, ESymbol::Stop);
        return;
    }
    if (Region == 1)
    {
        using namespace GinkgoStreet;
        static const TCHAR* const Districts[] = {TEXT("Ginkgo Street"), TEXT("Meridian Observatory"),
            TEXT("Orchard Court"), TEXT("Tidal Pools"), TEXT("Stillwater Bay")};
        static_assert(UE_ARRAY_COUNT(Districts) == Stops);
        for (int I = 0; I < Stops; ++I)
        {
            const auto District = GinkgoStreet::Frame(I);
            const auto L = District.InverseTransformPosition(Pilot.WheelEye) * .01;
            if (L.X < 0. || L.X > 25. || FMath::Abs(L.Y) > 29.45) continue;
            SetFrame(District * Wheel, World);
            Area = FString::Printf(TEXT("West Line   /   L%02d"), I + 1);
            Place = Districts[I];
            Range = 38.;
            if (L.Z < 0.)
            {
                Area += TEXT("   /   Platform");
                Block({CommonsX, 0}, {3.6, 29.4});
                Block({CommonsX, CommonsY}, {ClearWidth * .5, ClearLength * .5});
                Lines.Add({{LocalRailX, RailEndY}, {LocalRailX, 29.4}, EFeature::Rail});
                Lines.Add({{CommonsX, CrossingY}, {LinkStart, CrossingY}, EFeature::Walkway});
                for (double Y : {FirstCarY, SecondCarY})
                    for (double Side : {-1., 1.}) Pin({SillStart, Y + Side * DoorOffset}, ESymbol::Stop);
            }
            else
            {
                // The canal and shops are one deck above the train.
                Block({6.9, 0}, {6.1, 29.4});
                if (I == 0)
                {
                    for (int Bay = -3; Bay <= 3; ++Bay)
                        if (Bay) Block({Front + 4.8, Bay * Pitch}, {4.8, Pitch * .46}, EFeature::Building);
                    Lines.Add({{6.9, -29.4}, {6.9, 29.4}, EFeature::Water});
                    for (double Y : {-Bridge, 0., Bridge})
                        Lines.Add({{4.8, Y}, {9., Y}, EFeature::Walkway});
                }
                Block({(StairX0 + StairX1) * .5, (StairY0 + StairY1) * .5}, {(StairX1 - StairX0) * .5, 1.2});
            }
            return;
        }
    }
    const auto Yard = MeridianCity::YardFrame();
    const auto YardEye = Yard.InverseTransformPosition(Pilot.WheelEye) * .01;
    if (Region == 2 && YardEye.X >= 104. && YardEye.X <= 181. && FMath::Abs(YardEye.Y) < 37.)
    {
        SetFrame(Yard * Wheel, World);
        Place = TEXT("Keel Yard");
        Range = 66.;
        Block({142., 0.}, {38., 2.});
        Block({113., -17.}, {2.5, 17.});
        Block({113., -32.75}, {6., 3.75});
        return;
    }
    // Project the curved neighbourhood onto the tangent at the player. A fixed
    // tangent at the rail stop would compress distant blocks into each other.
    const double Angle = FMath::RadiansToDegrees(FMath::Atan2(Pilot.WheelEye.Z, Pilot.WheelEye.Y));
    const auto Deck = MeridianHabitat::DeckFrame(0., Angle);
    SetFrame(Deck * Wheel, World);
    const int Bay = FMath::Clamp(FMath::RoundToInt(FMath::UnwindDegrees(Angle - (Region == 1 ? 0. : 180.)) / 3.), -22, 22);
    Place = MeridianDistricts::Parcel(Region, Bay, 0, 0).Quarter;
    const auto RailCentre = Local((Platform * Wheel).GetLocation());
    Range = 94.;
    if (Region == 1 && Bay == 0 && Eye.X > 42.) Place = TEXT("Lantern Court");
    if (Region == 1 && Bay == 0 && Eye.X > 85. && Rail.Y > -44.) Place = TEXT("Glass Garden");
    if (Region == 2 && Bay >= 0 && Bay <= 2 && Eye.X > 42.) Place = TEXT("Kiln Market");
    if (MeridianCity::AtPlatform(Rail))
    {
        Place = MeridianCity::StopName(Region);
        Area = Region == 1 ? TEXT("Crossline   /   A") : TEXT("Crossline   /   B");
        Range = 37.;
    }
    // Cache the same parcel footprints used by the station mesh generator.
    struct FLot { FVector Centre; FVector2D Half; };
    static const auto Parcels = [] {
        TArray<FLot> Lots;
        MeridianDistricts::ForEachPlot([&](int, int, int, int, const MeridianDistricts::FLot& Plot, const FTransform& Lot)
        {
            const auto Size = Lot.GetScale3D();
            Lots.Add({Lot.GetLocation(), {Size.X * (Plot.Use >= MeridianDistricts::Reading ? 11. : 18.), Size.Y * 23.}});
        });
        return Lots;
    }();
    for (const auto& Lot : Parcels)
        if (FVector::DistSquared(Lot.Centre, Pilot.WheelEye) < FMath::Square((Range + 40.) * 100.))
            Block(FVector2D(Deck.InverseTransformPosition(Lot.Centre)) * .01, Lot.Half, EFeature::Building);
    if (FMath::Abs(RailCentre.Y) < Range + 25.)
    {
        Block(RailCentre + FVector2D(-7., 11.), {5., 13.4});
        Lines.Add({RailCentre - FVector2D(0., Range * 2.), RailCentre + FVector2D(0., Range * 2.), EFeature::Rail});
        Pin(RailCentre + FVector2D(-2.3, 0), ESymbol::Stop);
    }
    Pin(Local((MeridianHabitat::Landing(Region) * Wheel).GetLocation()), ESymbol::Lift);
    if (Region == 2 && Bay >= 0 && Bay <= 2)
        for (const auto& Light : MeridianCity::LivingLights)
            if (Light.Kind == MeridianCity::ELight::Stall)
                Block(Local((MeridianHabitat::DeckFrame(0., 183.) * Wheel).TransformPosition(Light.At * 100.)), {3., 4.}, EFeature::Building);
}

// Trace equal elevations on the same ground mesh that supports the pilot.
// A margin keeps the cached lines valid as the player moves within the tile.
void FSurveyFieldMap::Contours(const FVector& World)
{
    const double Step = Range / 6.;
    if (FVector::DistSquared(World, TerrainOrigin) > FMath::Square(Step * 100.))
    {
        TerrainOrigin = World;
        Relief.Reset();
        constexpr int N = 15;
        double H[N][N], Low = DBL_MAX, High = -DBL_MAX;
        const auto Point = [Step](int X, int Y) { return FVector2D(X - N / 2, Y - N / 2) * Step; };
        for (int X = 0; X < N; ++X)
            for (int Y = 0; Y < N; ++Y)
            {
                const auto Offset = Frame.TransformVectorNoScale(FVector(Point(X, Y), 0.) * 100.);
                H[X][Y] = (SurveyTerrain::GroundRadius(World + Offset) - SurveyTerrain::MeanRadius) * .01;
                Low = FMath::Min(Low, H[X][Y]);
                High = FMath::Max(High, H[X][Y]);
            }
        const double Interval = FMath::Max(.25, FMath::Pow(2., FMath::CeilToDouble(FMath::Log2((High - Low + .01) / 16.))));
        for (double Z = FMath::CeilToDouble(Low / Interval) * Interval; Z < High; Z += Interval)
            for (int X = 1; X < N; ++X)
                for (int Y = 1; Y < N; ++Y)
                {
                    FVector2D Hit(0., 0.);
                    bool First = true;
                    auto Edge = [&](int A, int B, int C, int D)
                    {
                        if ((H[A][B] < Z) == (H[C][D] < Z)) return;
                        const auto V = FMath::Lerp(Point(A, B), Point(C, D), (Z - H[A][B]) / (H[C][D] - H[A][B]));
                        if (First) Hit = V;
                        else Relief.Add({Hit, V, EFeature::Contour});
                        First = !First;
                    };
                    Edge(X - 1, Y - 1, X, Y - 1);
                    Edge(X, Y - 1, X, Y);
                    Edge(X, Y, X - 1, Y);
                    Edge(X - 1, Y, X - 1, Y - 1);
                }
    }
    const auto Origin = Local(TerrainOrigin);
    for (auto L : Relief) Lines.Add({Origin + L.A, Origin + L.B, L.Kind});
}
