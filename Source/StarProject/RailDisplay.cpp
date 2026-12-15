#include "RailDisplay.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "StationCity.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

using ERailPhase = MeridianCity::ERailPhase;

FRailDisplay FRailDisplay::Read(const UStationCity& City, bool West)
{
    if (West)
    {
        const auto& Line = City.WestLine;
        return {Line.Phase, Line.At, Line.To, GinkgoStreet::Stops, int(FMath::CeilToInt(Line.Remaining())),
            int(FMath::RoundToInt(Line.Speed * 3.6)), Line.Position};
    }
    // At an open terminus the destination sign advertises the upcoming departure.
    const int Target = City.Phase == ERailPhase::Open ? 3 - City.At : City.Destination();
    return {City.Phase, City.At - 1, Target - 1, 2, City.CrosslineSeconds(),
        int(FMath::RoundToInt(City.CrosslineSpeed() * 3.6)), City.Fraction};
}

FString FRailDisplay::Stop(int Index) const
{
    return Count == 2 ? FString(MeridianCity::StopName(Index + 1)).ToUpper() : GinkgoStreet::StopName(Index);
}

FString FRailDisplay::Code(int Index) const
{
    return Count == 2 ? FString(Index ? TEXT("B") : TEXT("A")) : FString::FromInt(Index + 1);
}

FString FRailDisplay::Status() const
{
    switch (Phase)
    {
    case ERailPhase::Closing: return TEXT("CLOSING");
    case ERailPhase::Opening: return TEXT("OPENING");
    case ERailPhase::Running: return FString::Printf(TEXT("%d s"), Seconds);
    default: return Count == 2 ? FString::Printf(TEXT("DEPARTS  %d s"), Seconds) : FString(TEXT("DOORS OPEN"));
    }
}

namespace
{
using Point = FVector2f;
const FLinearColor Ivory(.94f, .95f, .84f), Mint(.20f, .94f, .78f), Amber(1.f, .57f, .125f);
const FLinearColor Glass(.005f, .018f, .022f), Muted(.46f, .62f, .59f);
constexpr float Width = 1200.f, Height = 180.f;
enum class EScreen { Diagram, End, Door };

class SRailDisplay final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SRailDisplay) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, UStationCity* InCity, int CarNumber, EScreen Style)
    {
        City = InCity;
        Car = CarNumber;
        Screen = Style;
        SetVisibility(EVisibility::HitTestInvisible);
    }
    virtual FVector2D ComputeDesiredSize(float) const override { return {Screen == EScreen::Door ? 400. : Width, Height}; }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle&, bool) const override
    {
        if (!City.IsValid()) return Layer;
        const bool West = Car != 0;
        const auto Info = FRailDisplay::Read(*City, West);
        const bool Moving = Info.Phase == ERailPhase::Running;
        const bool Warning = Info.Phase == ERailPhase::Closing || Info.Phase == ERailPhase::Opening;
        const FLinearColor LineInk = West ? Mint : Amber;
        const auto* White = FCoreStyle::Get().GetBrush("WhiteBrush");
        auto Rect = [&](float X, float Y, float W, float H, FLinearColor Colour, int Z = 0)
        {
            FSlateDrawElement::MakeBox(Out, Layer + Z, G.ToPaintGeometry(Point(W,H), FSlateLayoutTransform(Point(X,Y))),
                White, ESlateDrawEffect::None, Colour);
        };
        const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        auto Label = [&](const FString& S, float X, float Y, int Size, FLinearColor Colour, float Align, float Room)
        {
            auto Font = FCoreStyle::GetDefaultFontStyle("Bold", Size);
            Point Extent(Measure->Measure(S, Font));
            if (Extent.X > Room)
            {
                Font.Size = FMath::FloorToInt(Size * Room / Extent.X);
                Extent = Point(Measure->Measure(S, Font));
            }
            const Point At(X - Extent.X * Align, Y - Extent.Y * .5f);
            FSlateDrawElement::MakeText(Out, Layer + 5, G.ToPaintGeometry(Extent, FSlateLayoutTransform(At)),
                S, Font, ESlateDrawEffect::None, Colour);
        };
        auto Dot = [&](float X, float Y, float Radius, FLinearColor Colour, int Z)
        {
            static const FSlateRoundedBoxBrush Circle(FLinearColor::White);
            FSlateDrawElement::MakeBox(Out, Layer + Z, G.ToPaintGeometry(Point(Radius*2, Radius*2),
                FSlateLayoutTransform(Point(X-Radius,Y-Radius))), &Circle, ESlateDrawEffect::None, Colour);
        };

        if (Screen == EScreen::Door)
        {
            // The two leaves on the illuminated control follow the real door aperture.
            const float Gap = City->Opening * 31.f;
            const auto Ink = Moving || Warning ? Amber : Mint;
            Rect(0, 0, 400, Height, Glass);
            for (float S : {-1.f, 1.f})
            {
                const float X = 200 + S * (24 + Gap);
                Rect(X-21, 20, 42, 71, Ink, 1);
                Rect(X-12, 29, 24, 29, Glass, 2);
            }
            Label(Moving ? TEXT("DOORS LOCKED") : Warning ? Info.Status() : TEXT("DOORS OPEN"),
                200, 133, 32, Ink, .5f, 365);
            return Layer + 5;
        }
        Rect(0, 0, Width, Height, Glass);
        if (Screen == EScreen::End)
        {
            // At the far end of an aisle only a single large line remains readable.
            Rect(31, 25, 130, 130, LineInk, 1);
            Label(Info.Code(Info.Target), 96, 89, 78, Glass, .5f, 112);
            Label(Info.Stop(Info.Target), 198, 87, 78, Ivory, 0, 626);
            Label(Info.Status(), 1165, 90, 65, Warning ? Amber : Mint, 1, 314);
            return Layer + 5;
        }

        Rect(32, 17, 65, 60, LineInk, 1);
        Label(West ? TEXT("W") : TEXT("X"), 64, 46, 36, Glass, .5f, 55);
        Label(West ? TEXT("WEST LINE") : TEXT("CROSSLINE"), 118, 32, 22, Ivory, 0, 179);
        Label(West ? FString::Printf(TEXT("CAR  %02d"), Car) : TEXT("A    /    B"), 119, 65, 18, Muted, 0, 166);
        Rect(296, 21, 2, 50, Muted, 1);
        Label(Info.Stop(Info.Target), 326, 46, 40, Ivory, 0, 389);
        if (Moving)
        {
            if (West)
            {
                // The Crossline has a separate door panel. West Line shares the speed field.
                Rect(735, 42, 31, 25, Amber, 1);
                Rect(740, 25, 21, 18, Amber, 1);
                Rect(745, 30, 11, 12, Glass, 2);
                Dot(750, 54, 4, Glass, 2);
            }
            Label(West ? TEXT("DIRECT") : TEXT("NONSTOP"), 920, 27, 16, Muted, 1, 181);
            Label(FString::Printf(TEXT("%d km/h"), Info.Kmh), 920, 60, 24, Ivory, 1, 181);
            Label(Info.Status(), 1169, 46, 40, Amber, 1, 209);
        }
        else Label(Info.Status(), 1169, 46, 32, Warning ? Amber : Mint, 1, 419);

        const float Margin = West ? 130.f : 52.f, Gap = (Width - 2 * Margin) / (Info.Count - 1);
        const float Pin = Margin + Gap * Info.Position, Dest = Margin + Gap * Info.Target;
        Rect(Margin, 103, Width - 2 * Margin, 6, FLinearColor(.096f,.16f,.16f), 1);
        if (FMath::Abs(Pin - Dest) > 1.f) Rect(FMath::Min(Pin,Dest), 102, FMath::Abs(Pin-Dest), 8, Amber, 2);
        for (int I = 0; I < Info.Count; ++I)
        {
            const float X = Margin + Gap * I;
            const bool Target = Info.Target == I;
            const FLinearColor Ink = Target ? Amber : Ivory;
            Dot(X, 106, Target ? 13 : 9, Ink, 3);
            const FString Name = Info.Code(I) + TEXT("  ") + Info.Stop(I);
            if (West)
                Label(Name, X, 147, 22, Ink, .5f, 215);
            else
            {
                const auto Extra = I ? TEXT("    /    KEEL YARD") : TEXT("    /    WEST LINE");
                Label(Name + Extra, X, 147, 22, Ink, I, 512);
            }
        }
        Dot(Pin, 106, 19, Glass, 4);
        Dot(Pin, 106, 15, Mint, 5);
        if (Info.Target != Info.Origin)
        {
            const float D = Info.Target > Info.Origin ? 1.f : -1.f;
            FSlateDrawElement::MakeLines(Out, Layer + 6, G.ToPaintGeometry(),
                TArray<Point>{{Pin-4*D,99},{Pin+4*D,106},{Pin-4*D,113}}, ESlateDrawEffect::None, Glass, true, 4.f);
        }
        else Dot(Pin, 106, 7, Glass, 6);
        return Layer + 6;
    }
private:
    TWeakObjectPtr<UStationCity> City;
    int Car = 0;
    EScreen Screen = EScreen::Diagram;
};
}

void UStationCity::InstallRailDisplays(USceneComponent* Parent, int CarNumber)
{
    auto* Face = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Survey/Vessel/M_CockpitDisplay"));
    auto* Frame = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Survey/OrbitalStation/Residence/SM_SignBoard"));
    auto Install = [&](FVector Metres, double Yaw, double Span, EScreen Type)
    {
        const FRotator Angle(Type == EScreen::Door ? 0. : Type == EScreen::End ? -3. : -6., Yaw, 0.);
        const auto Page = SNew(SRailDisplay, this, CarNumber, Type);
        const auto Pixels = Page->ComputeDesiredSize(1.f);
        const FVector Centre = Metres * 100.;
        auto* Casing = NewObject<UStaticMeshComponent>(GetOwner());
        Casing->SetupAttachment(Parent);
        Casing->SetStaticMesh(Frame);
        Casing->SetRelativeLocationAndRotation(Centre - Angle.Vector() * 3.2, Angle);
        Casing->SetRelativeScale3D(FVector(1., Span + .08, Span * Pixels.Y / Pixels.X + .038));
        Casing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Casing->SetCanEverAffectNavigation(false);
        Casing->SetCastShadow(false);
        Casing->SetCullDistance(2200.f);
        Casing->RegisterComponent();

        // Anchor to the same rigid frame as the doors. Use the ship's unlit screen
        // pass to avoid smearing the moving glyphs during temporal reconstruction.
        auto* Screen = NewObject<UWidgetComponent>(GetOwner());
        Screen->SetupAttachment(Parent);
        Screen->SetRelativeLocationAndRotation(Centre, Angle);
        Screen->SetRelativeScale3D(FVector(Span * 100. / Pixels.X));
        Screen->SetWidgetSpace(EWidgetSpace::World);
        Screen->SetDrawSize(Pixels);
        Screen->SetBlendMode(EWidgetBlendMode::Transparent);
        Screen->SetMaterial(0, Face);
        Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Screen->SetCanEverAffectNavigation(false);
        Screen->SetCastShadow(false);
        Screen->SetWindowFocusable(false);
        Screen->SetTickWhenOffscreen(false);
        Screen->SetCullDistance(2200.f);
        Screen->SetRedrawTime(.125f);
        Screen->ComponentTags.Add(Type == EScreen::Door ? TEXT("RailDoors") :
            Type == EScreen::End ? TEXT("RailTerminus") : TEXT("RailDiagram"));
        Screen->RegisterComponent();
        Screen->SetSlateWidget(Page);
    };

    if (CarNumber == 0)
    {
        Install({1.969, 0., 2.067}, 180., 2.34, EScreen::Diagram);
        Install({1.837, 0., 1.43}, 180., .66, EScreen::Door);
        for (double Sign : {-1., 1.})
            Install({0., Sign * 6.565, 2.74}, -90. * Sign, 2.38, EScreen::End);
        return;
    }
    using namespace GinkgoStreet;
    const double Y = CarNumber == 1 ? FirstCarY : SecondCarY;
    for (double Sign : {-1., 1.})
    {
        const double Door = Y + Sign * DoorOffset;
        Install({LocalRailX - 1.144, Door, 2.391}, 0., 1.86, EScreen::Diagram);
        Install({LocalRailX + 1.051, Door, 2.391}, 180., 1.86, EScreen::Diagram);
        Install({LocalRailX, Y + Sign * 7.681, 2.397}, -90. * Sign, 1.847, EScreen::End);
    }
}
