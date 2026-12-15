#include "SurveyMode.h"
#include "SurveyPort.h"
#include "SurveySettlement.h"

FSurveyRouteLeg ASurveyPawn::RouteLeg() const
{
    if (Destination < 20 || !Marks.IsValidIndex(Destination - 20) ||
        Marks[Destination - 20].Source != TEXT("Exchange dispatch") || !IsValid(Quarry) ||
        !IsValid(Ship) || !IsValid(Port) || !MeridianSignals() || VisibleDestination() != Destination)
        return {};

    const FVector P = GetActorLocation(), ShipAt = ShipPosition(), Counter = Quarry->ServicePoint();
    if (bFlying) return {Counter, TEXT("Quarry 04"), {}};
    if (bInCabin || bDrivingRover || StationRegion() != INDEX_NONE) return {};
    if (bRiding || TravelTarget != INDEX_NONE || LiftBank != INDEX_NONE)
        return {ShipAt, TEXT("Your ship"), {}};
    if (GravityAt(P).Zone != ESurveyGravity::Planet) return {};
    if (FVector::DistSquared(P, Counter) < FMath::Square(40000.))
        return {Counter, TEXT("Quarry 04 / sample counter"), TEXT("Walk to the counter  /  F to log the core")};

    const FSurveyRouteLeg Walk{ShipAt, TEXT("Your ship"), bHatchOpen
        ? TEXT("Board through the port hatch") : TEXT("Walk to the port hatch  /  F to open")};
    const FVector City = Port->StationExit(true), Airport = Port->StationExit(false);
    const bool InCity = FVector::DistSquared(P, City) < FVector::DistSquared(P, Airport);
    const bool ShipInCity = FVector::DistSquared(ShipAt, City) < FVector::DistSquared(ShipAt, Airport);
    if (InCity && !ShipInCity)
    {
        // The Exchange now opens onto the L01 skywalk, above the street and express lobby.
        const auto& Frame = Port->GetActorTransform();
        const FVector Eye = Frame.InverseTransformPosition(P) * .01;
        int Lift = INDEX_NONE;
        double Best = FMath::Square(750.);
        for (int I = 0; I < Port->Stops().Num(); ++I)
        {
            const auto& Stop = Port->Stops()[I];
            if (Stop.Network != "HubLift" || FMath::Abs(Eye.Z - Stop.Local.Z - 1.75) > 4.) continue;
            const double Distance = FVector::DistSquared2D(Eye, Stop.Local);
            if (Distance < Best) { Best = Distance; Lift = I; }
        }
        if (Lift != INDEX_NONE && Port->Stops()[Lift].Label != TEXT("Civic station / lobby"))
            return {Port->StopEye(Lift), Port->Stops()[Lift].Label + TEXT(" / lift"),
                TEXT("F at the lift  /  Select MX for the express")};
        return {City, TEXT("Civic Commons / express"), TEXT("Meridian Express to spaceport  /  T on platform")};
    }
    if (!InCity && ShipInCity)
        return {Airport, TEXT("Spaceport / express"), TEXT("Meridian Express to Civic Commons  /  T on platform")};
    if (InCity || FVector::DistSquared(P, Airport) > FMath::Square(100000.)) return Walk;

    // Each airport bank starts at the express terminal, followed by its six hangars.
    for (int Bank = 0; Bank < 2; ++Bank)
    {
        const auto& Stops = Port->TransferLifts[Bank].Stops;
        for (int I = 1; I < Stops.Num(); ++I)
        {
            if (FVector::DistSquared(ShipAt, Port->StopEye(Stops[I])) > FMath::Square(11000.)) continue;
            const int Pad = Bank * 6 + I - 1;
            if (FVector::DistSquared(ShipAt, Port->PadPosition(Pad)) > FMath::Square(4000.)) continue;
            const FString Name = FString::Printf(TEXT("Hangar %02d"), Pad + 1);
            int From = Stops[0];
            for (int Stop : Stops)
                if (FVector::DistSquared(P, Port->StopEye(Stop)) < FVector::DistSquared(P, Port->StopEye(From)))
                    From = Stop;
            if (From == Stops[I] || FVector::DistSquared(P, ShipAt) < FMath::Square(4500.))
                return {ShipAt, Name + TEXT(" / your ship"), Walk.Hint};
            return {Port->StopEye(From), Port->Stops()[From].Label, TEXT("Take the lift to ") + Name};
        }
    }
    return Walk;
}
