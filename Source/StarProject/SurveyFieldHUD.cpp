#include "SurveyMode.h"
#include "SurveyFieldMap.h"
#include "RailDisplay.h"
#include "StationCity.h"
#include "StationResidence.h"
#include "SurveyOrbitalStation.h"
#include "SurveyRover.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GlobalRenderResources.h"
#include "Styling/CoreStyle.h"

namespace
{
using V = FVector2D;
using Ink = FLinearColor;
const Ink Mint(.34f, .94f, .81f), Paper(.94f, .99f, 1.f), Gold(1.f, .66f, .25f);
const Ink Deep(.004f, .014f, .023f), Mist(.67f, .83f, .85f);
Ink Fade(Ink C, float Alpha) { C.A = Alpha; return C; }
V Radial(double Degrees)
{
    const double A = FMath::DegreesToRadians(Degrees);
    return {FMath::Sin(A), -FMath::Cos(A)};
}

// Work in a common HUD scale and submit the entire chart as one translucent batch.
// No second view of the level or per-frame GPU readback.
struct FFieldInk
{
    UCanvas& Page;
    double Scale, W, H;
    TArray<FCanvasUVTri> Triangles;
    explicit FFieldInk(UCanvas& In, double Size = 1.) : Page(In)
    {
        Scale = Size * FMath::Clamp(FMath::Min(In.ClipX / 1350., In.ClipY / 870.), .6, 2.5);
        W = In.ClipX / Scale;
        H = In.ClipY / Scale;
    }

    void Tri(V A, V B, V C, Ink Ca, Ink Cb, Ink Cc)
    {
        auto& T = Triangles.AddDefaulted_GetRef();
        T.V0_Pos = A * Scale; T.V1_Pos = B * Scale; T.V2_Pos = C * Scale;
        T.V0_Color = Ca; T.V1_Color = Cb; T.V2_Color = Cc;
    }
    void Line(V A, V B, double Width, Ink C)
    {
        const V D = (A - B).GetSafeNormal();
        const V Normal(-D.Y, D.X);
        // Canvas primitives are drawn after scene AA. Feather thin strokes so
        // the rotating plan stays continuous at shallow angles.
        if (Width * Scale < 2.)
        {
            const Ink Clear = Fade(C, 0.f);
            const V Edge = Normal * FMath::Max(Width, 1. / Scale);
            for (const V Offset : {Edge, -Edge})
            {
                Tri(A, B, A + Offset, C, C, Clear);
                Tri(B, B + Offset, A + Offset, C, Clear, Clear);
            }
            return;
        }
        const V N = Normal * Width * .5;
        Tri(A - N, A + N, B + N, C, C, C);
        Tri(B + N, B - N, A - N, C, C, C);
    }
    void Disc(V Centre, V Size, Ink Inner, Ink Outer, int Steps = 64)
    {
        V Last = Centre + V(0, -Size.Y);
        for (int I = 1; I <= Steps; ++I)
        {
            const V Next = Centre + Size * Radial(I * 360. / Steps);
            Tri(Centre, Last, Next, Inner, Outer, Outer);
            Last = Next;
        }
    }
    void Arc(V Centre, double Radius, double Width, Ink C, double From = 0., double To = 360., int Steps = 72)
    {
        V A = Radial(From);
        const double In = Radius - Width * .5, Out = Radius + Width * .5;
        for (int I = 1; I <= Steps; ++I)
        {
            const V B = Radial(FMath::Lerp(From, To, double(I) / Steps));
            if (Width * Scale < 2.) Line(Centre + A * Radius, Centre + B * Radius, Width, C);
            else
            {
                Tri(Centre + A * In, Centre + A * Out, Centre + B * Out, C, C, C);
                Tri(Centre + A * In, Centre + B * Out, Centre + B * In, C, C, C);
            }
            A = B;
        }
    }
    void Diamond(V P, double R, Ink Colour)
    {
        for (int I = 0; I < 4; ++I)
        {
            const V A = P + Radial(I * 90.) * R, B = P + Radial((I + 1) * 90.) * R;
            Line(A, B, 4., Deep);
            Line(A, B, 1.8, Colour);
        }
    }
    void Flush()
    {
        if (!Triangles.Num()) return;
        FCanvasTriangleItem Batch(Triangles, GWhiteTexture);
        Batch.BlendMode = SE_BLEND_Translucent;
        Page.DrawItem(Batch);
        Triangles.Reset();
    }

    // Position is on the vertical centre of the line. Fit long place names and
    // translated/user-entered navigation marks without moving the map.
    void Text(const FString& Value, V At, double Points, Ink Tint, bool Bold, double MaxWidth, double Align = 0., int Spacing = 0)
    {
        if (Value.IsEmpty() || MaxWidth <= 0.) return;
        auto Font = FCoreStyle::GetDefaultFontStyle(Bold ? "Bold" : "Regular", FMath::Max(7, FMath::RoundToInt(Points * Scale)));
        Font.LetterSpacing = Spacing;
        const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const V Extent = V(Measure->Measure(Value, Font));
        const double Fit = FMath::Min(1., MaxWidth * Scale / FMath::Max(Extent.X, 1.));
        const V TopLeft = At * Scale - Extent * V(Align, .5) * Fit;
        // Canvas validates a UFont before using the Slate face and point size.
        FCanvasTextItem Item(V(FMath::RoundToDouble(TopLeft.X), FMath::RoundToDouble(TopLeft.Y)),
            FText::FromString(Value), GEngine->GetMediumFont(), Tint);
        Item.SlateFontInfo = Font;
        Item.Scale = V(Fit, Fit);
        Item.EnableShadow(Fade(Deep, .95f * Tint.A));
        Page.DrawItem(Item);
    }
};

constexpr double Rim = 91.;
using FPolygon = TArray<V, TInlineAllocator<72>>;

// Draw behind the compass so the leading edge of the caption slips under
// its bezel. The caption and its soft backing leave the screen together.
void DrawArrival(FFieldInk& Draw, const FSurveyFieldMap& Map, V Centre, double Slide)
{
    if (Slide >= 1.) return;
    const double MaxTitle = FMath::Min(328., Draw.W * .46 - Centre.X - 126.);
    if (MaxTitle <= 0.) return;
    const V Anchor = Centre + V(126. - 174. * Slide, 0.);
    const float Alpha = float(1. - FMath::SmoothStep(.18, 1., Slide));
    Draw.Disc(Anchor + V(36., 0.), {408., 145.}, Fade(Deep, .84f * Alpha), Fade(Deep, 0.f));
    Draw.Disc(Anchor + V(96., 0.), {250., 86.}, Fade(Deep, .42f * Alpha), Fade(Deep, 0.f));
    const V Pin = Anchor + V(6., -20.);
    const Ink Accent = Fade(Mint, Alpha);
    Draw.Arc(Pin, 5., 1.6, Accent, 228., 492., 20);
    for (double S : {-1., 1.}) Draw.Line(Pin + V(S * 3.75, 3.2), Pin + V(0, 9), 1.5, Accent);
    Draw.Disc(Pin, {1.6, 1.6}, Accent, Accent, 10);
    Draw.Flush();
    Draw.Text(Map.AreaCaption().ToUpper(), Anchor + V(22, -18), 10.5, Accent, true, MaxTitle - 22., 0., 120);
    Draw.Text(Map.Place, Anchor + V(0, 14), 21., Fade(Paper, Alpha), true, MaxTitle);
}

// Clip long streets, contour lines and grid lines to the compass.
void Chord(FFieldInk& Draw, V Centre, V A, V B, double Width, Ink C)
{
    const V D = (B - A).GetSafeNormal();
    const double T = -A.Dot(D);
    const double H = FMath::Square(Rim - Width * .5) - (A + T * D).SizeSquared();
    if (H <= 0.) return;
    const double Half = FMath::Sqrt(H);
    const double Start = FMath::Max(0., T - Half), End = FMath::Min((B - A).Size(), T + Half);
    if (End > Start) Draw.Line(Centre + A + D * Start, Centre + A + D * End, Width, C);
}

void FloorShape(FFieldInk& Draw, V Centre, const FSurveyFieldMap& Map, const FSurveyFieldMap::FBlock& B)
{
    using Feature = FSurveyFieldMap::EFeature;
    const V P = Map.Project(B.Centre) * Rim, Half = B.Half * (Rim / Map.Range);
    FPolygon Shape, Clipped;
    const bool Dome = B.Kind == Feature::Dome, Pad = B.Kind == Feature::Pad;
    if (Dome)
    {
        for (int I = 0; I < 48; ++I) Shape.Add(P + Radial(I * 7.5) * Half);
    }
    else
    {
        const V X(Map.Right.X * Half.X, -Map.Forward.X * Half.X);
        const V Y(Map.Right.Y * Half.Y, -Map.Forward.Y * Half.Y);
        Shape = {P - X - Y, P + X - Y, P + X + Y, P - X + Y};
    }
    if (P.Size() + Half.Size() > Rim)
    {
        // Convex clipping keeps rooms that cross the edge of the dial visible.
        static const auto Normals = [] {
            FPolygon Result;
            for (int I = 0; I < 48; ++I) Result.Add(Radial(I * 7.5));
            return Result;
        }();
        for (const V N : Normals)
        {
            if (Shape.Num() < 3) return;
            if (N.Dot(P) + Half.Size() < Rim) continue;
            Clipped.Reset();
            V A = Shape.Last();
            for (V Q : Shape)
            {
                const double DA = N.Dot(A) - Rim, DQ = N.Dot(Q) - Rim;
                if ((DA < 0.) != (DQ < 0.)) Clipped.Add(FMath::Lerp(A, Q, DA / (DA - DQ)));
                if (DQ < 0.) Clipped.Add(Q);
                A = Q;
            }
            Shape = Clipped;
        }
    }
    const Ink Fill = B.Kind == Feature::Building ? Ink(.09f, .21f, .26f, .68f) :
        Pad ? Ink(.08f, .23f, .28f, .85f) : Ink(.075f, .26f, .27f, .65f);
    for (int I = 2; I < Shape.Num(); ++I)
        Draw.Tri(Centre + Shape[0], Centre + Shape[I - 1], Centre + Shape[I], Fill, Fill, Fill);
    for (int I = 0; I < Shape.Num(); ++I)
        Draw.Line(Centre + Shape[I], Centre + Shape[(I + 1) % Shape.Num()], Pad ? 1.4 : 1., Fade(Mist, Pad ? .82f : .47f));
}

void MapSymbol(FFieldInk& Draw, V P, FSurveyFieldMap::ESymbol Kind)
{
    using Symbol = FSurveyFieldMap::ESymbol;
    Draw.Disc(P, {6.4, 6.4}, Deep, Fade(Deep, .92f), 16);
    if (Kind == Symbol::Lift)
    {
        for (double D : {-1., 1.})
        {
            Draw.Line(P + V(-3., D), P + V(0., D * 4.), 1.5, Mint);
            Draw.Line(P + V(0., D * 4.), P + V(3., D), 1.5, Mint);
        }
    }
    else if (Kind == Symbol::Vessel)
    {
        Draw.Tri(P + V(0,-5), P + V(-4,3), P + V(4,3), Paper, Mist, Mist);
        Draw.Line(P + V(0,2), P + V(0,4), 2., Paper);
    }
    else if (Kind == Symbol::Rover)
    {
        Draw.Line(P + V(-4,0), P + V(4,0), 4., Paper);
        for (double S : {-2.5, 2.5}) Draw.Line(P + V(S, 1), P + V(S, 4), 2., Paper);
    }
    else if (Kind == Symbol::Service)
    {
        Draw.Line(P + V(-4,0), P + V(4,0), 1.8, Gold);
        Draw.Line(P + V(0,-4), P + V(0,4), 1.8, Gold);
    }
    else Draw.Arc(P, 3.3, 1.8, Kind == Symbol::Mark ? Paper : Mint, 0., 360., 16);
}
}

void ASurveyHUD::DrawFieldMap(const ASurveyPawn& Pilot, const FVector* Target)
{
    if (!FSurveyFieldMap::Visible(Pilot)) return;
    if (!FieldMap) FieldMap = MakeShared<FSurveyFieldMap>();
    auto& Map = *FieldMap;
    Map.Update(Pilot);
    FFieldInk Draw(*Canvas, .8);
    Draw.Triangles.Reserve(1400);
    const V Centre(132., 132.);
    const auto Point = [&Map](V Local) { return Map.Project(Local) * Rim; };
    DrawArrival(Draw, Map, Centre, Map.TitleRetraction(GetWorld()->GetTimeSeconds()));
    Draw.Disc(Centre + V(0, 114.), {158., 60.}, Fade(Deep, .82f), Fade(Deep, 0.f));
    Draw.Disc(Centre, {106, 106}, Deep, Fade(Deep, .68f));
    Draw.Disc(Centre, {Rim + 8., Rim + 8.}, Deep, Deep);
    Draw.Disc(Centre, {Rim, Rim}, Ink(.019f,.073f,.095f,.94f), Fade(Deep,.89f));
    const double Step = Map.Range > 1000. ? 250. : Map.Range > 550. ? 200. : Map.Range > 300. ? 100. :
        Map.Range > 100. ? 50. : Map.Range > 55. ? 20. : Map.Range > 28. ? 10. : Map.Range > 12. ? 5. : 1.;
    for (int Axis = 0; Axis < 2; ++Axis)
    {
        const V Across = Axis ? V(1, 0) : V(0, 1), Along = Axis ? V(0, 1) : V(1, 0);
        const double Shift = FMath::Fmod(Map.Eye.Dot(Across), Step);
        for (int I = -6; I <= 6; ++I)
        {
            const V A = Map.Eye + Across * (I * Step - Shift);
            Chord(Draw, Centre, Point(A - Along * Map.Range), Point(A + Along * Map.Range), 1., Fade(Mist, .105f));
        }
    }
    for (const auto& B : Map.Blocks) FloorShape(Draw, Centre, Map, B);
    for (const auto& L : Map.Lines)
    {
        const bool Relief = L.Kind == FSurveyFieldMap::EFeature::Contour;
        const bool Rail = L.Kind == FSurveyFieldMap::EFeature::Rail;
        const V A = Point(L.A), B = Point(L.B);
        if (L.Kind == FSurveyFieldMap::EFeature::Water)
        {
            Chord(Draw, Centre, A, B, 2.19 * Rim / Map.Range, Ink(.018f, .095f, .145f));
            continue;
        }
        if (!Relief) Chord(Draw, Centre, A, B, Rail ? 4. : 5.5, Fade(Deep, .83f));
        Chord(Draw, Centre, A, B, Relief ? 1. : Rail ? 2. : 3., Relief ? Fade(Mint, .37f) : Rail ? Mint : Mist);
    }
    // A transparent viewing sector leaves all crossings and deck boundaries legible.
    for (int I = -36; I < 36; I += 4)
        Draw.Tri(Centre, Centre + Radial(I) * Rim, Centre + Radial(I + 4) * Rim,
            Fade(Mint, .38f), Fade(Mint, 0.f), Fade(Mint, 0.f));

    const V North = Point(Map.Eye + Map.North * Map.Range).GetSafeNormal();
    Draw.Arc(Centre, Rim, 1., Fade(Mist, .46f));
    Draw.Arc(Centre, Rim + 9., 1., Fade(Mist, .35f));
    for (int I = 0; I < 48; ++I)
    {
        const V D = Radial(7.5 * I);
        Draw.Line(Centre + D * (I % 4 ? 96. : 93.), Centre + D * 99., I % 4 ? 1. : 1.6, Fade(Paper, I % 4 ? .5f : .90f));
    }
    Draw.Arc(Centre, 100., 2.3, Mint, -12., 12., 10);
    if (!North.IsNearlyZero()) Draw.Disc(Centre + North * 99., {10,10}, Deep, Deep, 20);
    TArray<V, TInlineAllocator<32>> Occupied;
    for (const auto& Pin : Map.Pins)
    {
        const V P = Point(Pin.Point);
        if (P.Size() < 16. || P.Size() > Rim - 6. || Pin.Kind == FSurveyFieldMap::ESymbol::Number) continue;
        if (Occupied.ContainsByPredicate([P](V Other) { return (P - Other).SizeSquared() < 144.; })) continue;
        Occupied.Add(P);
        MapSymbol(Draw, Centre + P, Pin.Kind);
    }
    if (Target)
    {
        const auto Aim = Point(Map.Local(*Target));
        if (!Aim.IsNearlyZero())
        {
            const V D = Aim.GetSafeNormal();
            const double Length = FMath::Clamp(Aim.Size(), 19., Rim - 8.);
            for (double I = 17.; I < Length - 9.; I += 8.)
                Draw.Line(Centre + D * I, Centre + D * (I + 3.), 1.65, Fade(Gold, .85f));
            Draw.Diamond(Centre + D * Length, 6., Gold);
        }
    }
    Draw.Disc(Centre, {16,16}, Deep, Fade(Deep,0.f));
    for (double S : {1.3, 1.})
    {
        const Ink C = S > 1. ? Deep : Paper;
        for (double Sign : {-1., 1.})
            Draw.Tri(Centre + V(0,-11) * S, Centre + V(8 * Sign,8) * S, Centre + V(0,4) * S, C, C, C);
    }
    Draw.Tri(Centre + V(0,-6), Centre + V(0,3), Centre + V(5,5), Mint, Mint, Mint);

    const double Width = Step * Rim / Map.Range;
    const V ScaleBar = Centre + V(-.5 * (Width + (North.IsNearlyZero() ? 54. : 105.)), 131.);
    Draw.Line(ScaleBar, ScaleBar + V(Width, 0), 1.4, Mist);
    for (double End : {0., Width}) Draw.Line(ScaleBar + V(End, -5), ScaleBar + V(End, 0), 1.3, Mist);
    Draw.Flush();

    if (!North.IsNearlyZero()) Draw.Text(TEXT("N"), Centre + North * 99., 9., Mint, true, 18., .5);
    for (const auto& Pin : Map.Pins)
    {
        if (Pin.Kind != FSurveyFieldMap::ESymbol::Number) continue;
        V P = Point(Pin.Point);
        // Leave the ship symbol at its actual position and label the bay beside it.
        if (Occupied.ContainsByPredicate([P](V Other) { return (P - Other).SizeSquared() < 144.; }))
            P.Y += P.Y > 0. ? -13. : 13.;
        if (P.Size() > 17. && P.Size() < Rim - 10.)
            Draw.Text(FString::Printf(TEXT("%02d"), Pin.Number), Centre + P, 9., Mist, true, 26., .5);
    }
    Draw.Text(FString::Printf(TEXT("%.0f m"), Step), ScaleBar + V(Width + 9, -3), 11.5, Mist, false, 54.);
    if (!North.IsNearlyZero())
    {
        Draw.Text(FString::Printf(TEXT("%03d°"), Map.Bearing()), ScaleBar + V(Width + 70, -3), 11.5, Mist, true, 46.);
    }
}

void ASurveyHUD::DrawFieldGuidance(const FString& Label, const FString& Course, const FString& Status)
{
    FFieldInk Draw(*Canvas, .9);
    Draw.Disc({Draw.W - 82., 4}, {530, 175}, Fade(Deep, .74f), Fade(Deep, 0.f));
    if (!Label.IsEmpty()) Draw.Diamond({Draw.W - 40., 43}, 6.5, Gold);
    Draw.Flush();
    const double Right = Draw.W - 60.;
    Draw.Text(Label, {Right, 43}, 14., Paper, true, Draw.W * .44, 1.);
    Draw.Text(Course, {Right, 70}, 11., Gold, true, Draw.W * .44, 1.);
    Draw.Text(Status, {Right, Label.IsEmpty() ? 43. : 97.}, 10.5, Mist, false, Draw.W * .44, 1.);
}

void ASurveyHUD::DrawFieldPrompts(const ASurveyPawn& Pilot, const FString& Hint, const FString& Action,
    const FString& Objective, float Pressure)
{
    FFieldInk Draw(*Canvas);
    const V End(Draw.W - 40., Draw.H - 45.);
    const double MaxWidth = Draw.W * .5 - 24.;
    const bool Notice = Pilot.NoticeUntil > GetWorld()->GetTimeSeconds();
    const bool Shortcuts = Action.IsEmpty() && Pilot.StationRegion() == INDEX_NONE && MaxWidth >= 385.;
    Draw.Disc(End + V(-100, 40), {MaxWidth + 180, 196}, Fade(Deep, .79f), Fade(Deep, 0.f));
    struct FShortcut { double Offset; const TCHAR* Key; const TCHAR* Name; };
    constexpr FShortcut Keys[] = {{370, TEXT("N"), TEXT("Navigation")}, {254, TEXT("R"), TEXT("Scan")},
        {172, TEXT("M"), TEXT("Mark")}, {90, TEXT("V"), TEXT("Instruments")}};
    if (Shortcuts)
    {
        for (const auto& Key : Keys)
        {
            const V P = End - V(Key.Offset, 0);
            Draw.Line(P - V(10, 0), P + V(10, 0), 19., Fade(Deep, .67f));
            Draw.Line(P + V(-9, 10), P + V(9, 10), 1.2, Fade(Mint, .77f));
        }
    }
    if (Pressure >= 0.f)
    {
        const V Left = End - V(238, 54);
        Draw.Line(Left, Left + V(238, 0), 5, Deep);
        Draw.Line(Left, Left + V(238 * FMath::Clamp(Pressure, 0.f, 1.f), 0), 4, Mint);
    }
    Draw.Flush();
    if (Shortcuts)
    {
        for (const auto& Key : Keys)
        {
            const V P = End - V(Key.Offset, 0);
            Draw.Text(Key.Key, P, 10., Paper, true, 17., .5);
            Draw.Text(Key.Name, P + V(17, 0), 10., Mist, false, 77.);
        }
    }
    else Draw.Text(Action, End, 11., Paper, true, MaxWidth, 1.);
    Draw.Text(Hint, End - V(0, !Shortcuts && Action.IsEmpty() ? 0. : 34.), 11., Mint, true, MaxWidth, 1.);
    const double Gap = Pressure >= 0.f ? 84. : 60.;
    if (Notice) Draw.Text(Pilot.Notice, End - V(0, Gap), 11., Paper, false, MaxWidth, 1.);
    Draw.Text(Objective, End - V(0, Gap + (Notice ? 28. : 0.)), 11., Gold, true, MaxWidth, 1.);
}

void ASurveyHUD::DrawRailPrompts(const ASurveyPawn& Pilot)
{
    using Phase = MeridianCity::ERailPhase;
    const bool West = Pilot.WestCoach != INDEX_NONE;
    const auto Info = FRailDisplay::Read(*Pilot.OrbitalStation->City, West);
    const bool Seated = West && !Pilot.OrbitalStation->Residence->SavedState().Seat.IsNone();
    const bool Notice = Pilot.NoticeUntil > GetWorld()->GetTimeSeconds() &&
        !(Seated && Pilot.Notice == Pilot.HandNotice);
    FString Key, Hint;
    if (Info.Phase == Phase::Open)
    {
        const bool InDoor = West ? FGinkgoLine::InThreshold(Pilot.CoachEye * .01)
                                 : MeridianCity::InCrosslineDoor(Pilot.WheelEye * .01);
        if (InDoor) Hint = TEXT("Step clear of the doors");
        else if (West)
        {
            Key = TEXT("1 - 5");
            Hint = TEXT("Select destination");
        }
        else
        {
            Key = TEXT("F");
            Hint = FString(TEXT("Depart for ")) + MeridianCity::StopName(Info.Target + 1);
        }
    }
    else if (Info.Phase == Phase::Closing) Hint = TEXT("Doors closing");
    else if (Info.Phase == Phase::Opening) Hint = TEXT("Doors opening");
    else if (Info.Seconds <= 6) Hint = FString(TEXT("Arriving at  ")) + Info.Stop(Info.Target);

    // Seat and route keys can coexist at a stop. Give door warnings priority.
    const bool SeatAction = West && (Seated || Pilot.bCoachSeatInReach) && (Hint.IsEmpty() || !Key.IsEmpty());
    if (Hint.IsEmpty() && !SeatAction && !Notice) return;
    FFieldInk Draw(*Canvas);
    const V P(Draw.W * .5, Draw.H - 43.);
    const bool Both = SeatAction && !Key.IsEmpty();
    Draw.Disc(P + V(0., 68.), {Both ? 465. : 349., Notice ? 176. : 140.}, Fade(Deep, .82f), Fade(Deep, 0.f));
    auto Action = [&](V K, const FString& Shortcut, double Half, const FString& Label)
    {
        Draw.Line(K - V(Half, 0.), K + V(Half, 0.), 25., Fade(Deep,.72f));
        Draw.Line(K + V(-Half, 12.), K + V(Half, 12.), 1.5, Mint);
        Draw.Flush();
        Draw.Text(Shortcut, K, 11., Mint, true, Half * 2., .5);
        Draw.Text(Label, K + V(Half + 12., 0.), 12., Paper, true, 222.);
    };
    if (!Key.IsEmpty()) Action(P - V(Both ? 132. : 79., 0.), Key, West ? 24. : 13., Hint);
    if (SeatAction) Action(P + V(Both ? 85. : Seated ? -29. : -20., 0.), TEXT("F"), 13., Seated ? TEXT("Stand") : TEXT("Sit"));
    Draw.Flush();
    if (Key.IsEmpty()) Draw.Text(Hint, P, 12., Gold, true, 380., .5);
    if (Notice && Pilot.Notice != Hint)
        Draw.Text(Pilot.Notice, P - V(0., Hint.IsEmpty() && !SeatAction ? 0. : 38.), 11., Paper, false, Draw.W * .52, .5);
}

void ASurveyHUD::DrawRoverInstruments(const ASurveyPawn& Pilot)
{
    FFieldInk Draw(*Canvas);
    const double Speed = Pilot.Rover->SpeedCmPerSecond() * .036;
    const V P(Draw.W - 108., Draw.H - 87.);
    Draw.Disc(P, {168., 140.}, Fade(Deep, .91f), Fade(Deep, 0.f));
    Draw.Arc(P, 60., 3., Fade(Mist, .43f), -123., 123.);
    const double Sweep = FMath::Clamp(FMath::Abs(Speed) / 45., 0., 1.) * 246.;
    if (Sweep > .1) Draw.Arc(P, 60., 3.5, Speed < 0 ? Gold : Mint, -123., -123. + Sweep);
    for (int I = 0; I <= 9; ++I)
    {
        const V D = Radial(-123. + I * (246. / 9.));
        Draw.Line(P + D * 49., P + D * 55., 1.5, Mist);
    }
    const V Help(40., Draw.H - 45.);
    Draw.Disc(Help + V(160., 40.), {550., 160.}, Fade(Deep, .85f), Fade(Deep, 0.f));
    Draw.Flush();
    Draw.Text(FString::FromInt(FMath::RoundToInt(FMath::Abs(Speed))), P - V(0., 4.), 26., Paper, true, 85., .5);
    Draw.Text(TEXT("km/h"), P + V(0., 21.), 10., Mint, true, 70., .5);
    Draw.Text(Speed < 0 ? TEXT("REVERSE") : TEXT("TR-06"), P + V(0., 48.), 10., Speed < 0 ? Gold : Paper, true, 95., .5, 96);
    const double Room = Draw.W - 264.;
    Draw.Text(TEXT("W/S  Drive     A/D  Steer     SPACE  Brake     V  View     F  Exit"), Help, 11., Paper, true, Room);
    if (Pilot.NoticeUntil > GetWorld()->GetTimeSeconds())
        Draw.Text(Pilot.Notice, Help - V(0., 34.), 11., Mint, false, Room);
}
