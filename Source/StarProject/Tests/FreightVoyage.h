#pragma once

class FAutomationTestBase;
class ASurveyPawn;

// A single world and contract throughout. No fixture spawn, checkpoint restore,
// developer controls or direct motion setters on the continuous trip.
enum class EVoyagePart { Control, LaunchPort, ToExchange, Collect, ToDock, LeaveDock, ToClaim };
void EnqueueCargoLeg(FAutomationTestBase& Test,ASurveyPawn& Pawn,EVoyagePart Part);
