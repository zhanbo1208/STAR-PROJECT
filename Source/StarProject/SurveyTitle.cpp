#include "SurveyTitle.h"
#include "SurveyTitleScene.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
constexpr int Caps[] = { 0, 30, 60, 90, 120, 144, 165, 240 };
struct FTitleLayout
{
    float Scale, Width, Height, Left;
    explicit FTitleLayout(const FGeometry& G)
    {
        const FVector2f Size(G.GetLocalSize());
        Scale = FMath::Max(.01f, FMath::Min(Size.Y / 900.f, Size.X / 1150.f));
        Width = Size.X / Scale;
        Height = Size.Y / Scale;
        Left = Width * .068f;
    }
    FSlateRect Button(int Row, bool Settings) const
    {
        float X = Left;
        float Y = Height * .54f + Row * 89.f;
        float W = 356.f, H = 66.f;
        if (Settings)
        {
            Y = Height * .395f + FMath::Min(Row,4) * 77.f;
            W = Row < 4 ? 420.f : 202.f;
            H = 59.f;
            if (Row == 5) X += 218.f;
        }
        return FSlateRect(X, Y, X + W, Y + H);
    }
};
}

void SSurveyTitle::Construct(const FArguments& Args)
{
    Scene = Args._Scene;
    Controller = Args._Controller;
    Start = Args._OnStart;
    bContinue = Args._CanContinue;
    FString Version;
    if (GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni)
        && !Version.IsEmpty())
        VersionLabel = TEXT("v") + Version;
    ForceVolatile(true);
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Survey/Title/M_TitleSky.M_TitleSky")))
    {
        Sky.Reset(UMaterialInstanceDynamic::Create(Material, GetTransientPackage()));
        SkyBrush.SetResourceObject(Sky.Get());
        SkyBrush.DrawAs = ESlateBrushDrawType::Image;
        Sky->SetScalarParameterValue(TEXT("Dissolve"), 0.f);
    }
}

void SSurveyTitle::Tick(const FGeometry& Geometry, double Now, float Delta)
{
    SLeafWidget::Tick(Geometry, Now, Delta);
    auto Shot = Scene.Pin();
    if (!Shot || !Sky.IsValid()) return;
    const FVector2f Size(Geometry.GetLocalSize());
    Sky->SetScalarParameterValue(TEXT("Aspect"), Size.X / FMath::Max(1.f, Size.Y));
    Sky->SetScalarParameterValue(TEXT("Seconds"), Shot->Seconds - FSurveyTitleScene::Shot);
    Sky->SetScalarParameterValue(TEXT("Dissolve"), Shot->Blend());
}

void SSurveyTitle::Activate(int Row, int Direction)
{
    auto* Graphics = UGameUserSettings::GetGameUserSettings();
    if (!bSettings)
    {
        if (Row == 0) Start.ExecuteIfBound();
        else if (Row == 1 && Graphics)
        {
            bSettings = true;
            Focus = 0;
            Quality = Graphics->GetOverallScalabilityLevel();
            bVSync = Graphics->IsVSyncEnabled();
            Limit = FMath::RoundToInt(Graphics->GetFrameRateLimit());
            float Normalized, Value, Low, High;
            Graphics->GetResolutionScaleInformationEx(Normalized, Value, Low, High);
            RenderScale = FMath::RoundToInt(Value);
        }
        else if (Row == 2 && Controller.IsValid())
            UKismetSystemLibrary::QuitGame(Controller.Get(), Controller.Get(), EQuitPreference::Quit, false);
        return;
    }

    switch (Row)
    {
        case 0:
            Quality = Quality < 0 ? 3 : (Quality + Direction + 5) % 5;
            break;
        case 1:
            // UE reserves zero for the project's default screen percentage.
            if (RenderScale == 0) RenderScale = Direction > 0 ? 50 : 100;
            else
            {
                RenderScale += Direction * 5;
                if (RenderScale < 50 || RenderScale > 100) RenderScale = 0;
            }
            break;
        case 2:
            bVSync = !bVSync;
            break;
        case 3:
        {
            constexpr int Count = UE_ARRAY_COUNT(Caps);
            int I = 0;
            while (I < Count && Caps[I] != Limit) ++I;
            Limit = Caps[(I + Count + Direction) % Count];
            break;
        }
        case 4:
            if (Graphics)
            {
                if (Quality >= 0) Graphics->SetOverallScalabilityLevel(Quality);
                Graphics->SetResolutionScaleValueEx(RenderScale);
                Graphics->SetVSyncEnabled(bVSync);
                Graphics->SetFrameRateLimit(Limit);
                Graphics->ApplyNonResolutionSettings();
                Graphics->SaveSettings();
            }
            [[fallthrough]];
        case 5:
            bSettings = false;
            Focus = 1;
            break;
    }
}

FReply SSurveyTitle::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    const auto K = Event.GetKey();
    const int Count = bSettings ? 6 : 3;
    const bool Back = K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Right;
    const bool Left = K == EKeys::Left || K == EKeys::Gamepad_DPad_Left;
    const bool Right = K == EKeys::Right || K == EKeys::Gamepad_DPad_Right;
    if (K == EKeys::Up || K == EKeys::Gamepad_DPad_Up) Focus = (Focus + Count - 1) % Count;
    else if (K == EKeys::Down || K == EKeys::Gamepad_DPad_Down) Focus = (Focus + 1) % Count;
    else if (bSettings && (Left || Right))
    {
        if (Focus < 4) Activate(Focus, Left ? -1 : 1);
        else Focus = Left ? 4 : 5;
    }
    else if (Back && bSettings) Activate(5);
    else if (!Event.IsRepeat() && (K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom))
        Activate(Focus);
    else return FReply::Unhandled();
    return FReply::Handled();
}

int SSurveyTitle::Hit(const FGeometry& Geometry, const FPointerEvent& Event) const
{
    const FTitleLayout Layout(Geometry);
    const FVector2f P(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) / Layout.Scale);
    for (int I = 0; I < (bSettings ? 6 : 3); ++I)
        if (Layout.Button(I, bSettings).ContainsPoint(P)) return I;
    return INDEX_NONE;
}

FReply SSurveyTitle::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
    const int Row = Hit(Geometry, Event);
    if (Row != INDEX_NONE && !Event.GetCursorDelta().IsNearlyZero()) Focus = Row;
    return FReply::Handled();
}

FReply SSurveyTitle::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
    Pressed = Hit(Geometry, Event);
    if (Pressed != INDEX_NONE) Focus = Pressed;
    return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this));
}

FReply SSurveyTitle::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
    return OnMouseButtonDown(Geometry, Event);
}

FReply SSurveyTitle::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
    const int Row = Pressed;
    Pressed = INDEX_NONE;
    if (Row != INDEX_NONE && Row == Hit(Geometry, Event))
    {
        const FTitleLayout Layout(Geometry);
        const float X = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()).X / Layout.Scale;
        Activate(Row, X < Layout.Left + 317.f ? -1 : 1);
    }
    return FReply::Handled().ReleaseMouseCapture();
}

namespace
{
const FLinearColor Paper(.91f,.96f,1.f);
const FLinearColor Aqua(.13f,.83f,.97f);
const FLinearColor Brass(1.f,.57f,.16f);

struct FTitleArt
{
    const FGeometry& G;
    FSlateWindowElementList& Out;
    int32 Layer;
    const FTitleLayout& L;
    void Path(TArray<FVector2f> P, FLinearColor Ink, float Weight, FVector2f Origin = FVector2f::ZeroVector) const
    {
        for (auto& Point : P) Point = (Point + Origin) * L.Scale;
        FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None,
            Ink, true, Weight * L.Scale);
    }
    void Text(const FString& Label, float X, float Y, float Size, FLinearColor Ink,
        float Align = 0, int Spacing = 0, bool Heavy = false) const
    {
        auto Font = FCoreStyle::GetDefaultFontStyle(Heavy ? "Bold" : "Regular", FMath::Max(8, FMath::RoundToInt(Size * L.Scale)));
        Font.LetterSpacing = Spacing;
        const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const FVector2f Extent(Measure->Measure(Label, Font));
        const FVector2f At(X * L.Scale - Extent.X * Align, Y * L.Scale - Extent.Y * .5f);
        FSlateDrawElement::MakeText(Out, Layer+1, G.ToPaintGeometry(Extent, FSlateLayoutTransform(At)),
            Label, Font, ESlateDrawEffect::None, Ink);
    }
    void Arc(FVector2f At, float RX, float RY, float Angle, float A, float B, FLinearColor Ink, float Weight) const
    {
        TArray<FVector2f> Points;
        for (int I = 0; I <= 64; ++I)
        {
            float T = FMath::Lerp(A, B, I / 64.f);
            float X = RX * FMath::Cos(T), Y = RY * FMath::Sin(T);
            Points.Emplace(X*FMath::Cos(Angle)-Y*FMath::Sin(Angle), X*FMath::Sin(Angle)+Y*FMath::Cos(Angle));
        }
        Path(MoveTemp(Points), Ink, Weight, At);
    }
    void Spark(FVector2f At, float R, FLinearColor Ink) const
    {
        TArray<FSlateVertex> V;
        TArray<SlateIndex> Faces;
        auto Add = [&](FVector2f P)
        {
            V.Add(FSlateVertex::Make(G.GetAccumulatedRenderTransform(), (At + P * R) * L.Scale,
                FVector2f(.5f,.5f), Ink.ToFColorSRGB()));
        };
        Add({0,0});
        for (int I=0; I<=64; ++I)
        {
            const float T = I * UE_PI / 32.f;
            const float X = FMath::Cos(T), Y = FMath::Sin(T);
            Add({X*X*X*.76f, Y*Y*Y});
            if (I>0) Faces.Append({0, SlateIndex(I), SlateIndex(I+1)});
        }
        auto Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"),
            FVector2f(R*2.f), L.Scale);
        FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, V, Faces, nullptr, 0, 0);
    }
    void Wordmark(float Clock) const
    {
        const FVector2f Top(L.Left, L.Height*.092f);
        const FVector2f C = Top + FVector2f(73,68);
        Arc(C,55,55,0,-1.18f,1.23f,Paper,3.6f);
        Arc(C,55,55,0,1.96f,4.36f,Paper,3.6f);
        Arc(C,85,18,-.56f,1.12f,3.91f,Aqua,3.f);
        Arc(C,85,18,-.56f,4.95f,7.24f,Aqua,3.f);
        Spark(C,72.f,Paper);
        Spark(C,29.f,FLinearColor(.003f,.012f,.029f));
        Spark(C,11.f,Aqua);
        const float T = -.39f + .09f*FMath::Sin(Clock * UE_PI / 9.f);
        Spark(C+FVector2f(72*FMath::Cos(T)+9.56f*FMath::Sin(T),-45*FMath::Cos(T)+15*FMath::Sin(T)),12,Brass);

        // Purpose-drawn, forward-raked 远星 lettering. Keep the cuts open even on small displays.
        const FVector2f Base = Top + FVector2f(179,6);
        auto Stroke = [&](TArray<FVector2f> P, float Width=9.f, FLinearColor Color=Paper)
        {
            for (auto& V : P) V.X += (94.f - V.Y) * .092f;
            Path(MoveTemp(P), Color, Width, Base);
        };
        Stroke({{2,5},{20,19}});
        Stroke({{0,37},{17,37},{17,76},{32,88},{101,88}},10);
        Stroke({{18,75},{1,91}});
        Stroke({{34,8},{91,8}});
        Stroke({{28,30},{98,30}});
        Stroke({{49,31},{48,54},{29,72}});
        Stroke({{72,30},{72,65},{77,70},{94,70},{98,59}});
        Stroke({{126,37},{126,5},{198,5},{198,37},{122,37}},8.f);
        Stroke({{128,21},{194,21}},6.f);
        Stroke({{134,45},{117,66}},8.f);
        Stroke({{128,55},{208,55}},8.f);
        Stroke({{129,72},{203,72}},7.f);
        Stroke({{164,44},{164,89}});
        Stroke({{113,89},{212,89}},10.f);
        // The Latin line repeats the angled terminals and the open crossbars.
        auto Glyph = [&](int Slot, TArray<FVector2f> P)
        {
            Path(MoveTemp(P), Aqua, 2.8f, Base + FVector2f(1.f+Slot*32.5f,117));
        };
        Glyph(0,{{0,14},{0,0},{17,0}});
        Glyph(0,{{1,7},{14,7}});
        for (int I : {1,5})
        {
            Glyph(I,{{0,14},{9,0},{11,0},{20,14}});
            Glyph(I,{{6,10},{16,10}});
        }
        for (int I : {2,6})
        {
            Glyph(I,{{0,14},{0,0},{15,0},{17,2},{17,6},{15,8},{1,8}});
            Glyph(I,{{10,8},{18,14}});
        }
        Glyph(3,{{17,0},{3,0},{0,2},{0,5},{3,7},{14,7},{17,9},{17,12},{14,14},{0,14}});
        Glyph(4,{{0,0},{19,0}});
        Glyph(4,{{9.5f,0},{9.5f,14}});
    }
    void Button(const FSlateRect& Rect, bool Selected, bool Held) const
    {
        const FVector2f P(Rect.Left, Rect.Top);
        const float W = Rect.Right - Rect.Left, H = Rect.Bottom - Rect.Top;
        const FLinearColor Tint = Held ? Paper : Selected ? Brass : Aqua;
        const TArray<FVector2f> Outline = {{0,12},{12,0},{W,0},{W,H-12},{W-12,H},{0,H},{0,12}};
        Path(Outline, Tint.CopyWithNewOpacity(Selected?.14f:.065f), Selected?7.f:4.f, P);
        Path(Outline, Tint, Selected?2.5f:1.6f, P);
        if (Selected)
        {
            Path({{-11,17},{-11,H-6}},Tint,3.5f,P);
            Path({{W-35,H},{W-12,H},{W,H-12},{W,H-30}},Tint,4.f,P);
        }
    }
    void Icon(FVector2f P, int Row, FLinearColor Ink) const
    {
        if (Row==0) Path({{-8,-11},{11,0},{-8,11},{-8,-11}}, Ink, 2.6f, P);
        if (Row==1)
        {
            for (int I=-1;I<=1;++I)
            {
                float Y=I*8.f, X=I==0?5.f:-4.f;
                Path({{-12,Y},{12,Y}}, Ink, 2.f, P);
                Path({{X,Y-3},{X,Y+3}}, Ink, 4.f, P);
            }
        }
        if (Row==2)
        {
            Arc(P,11,11,0,-.98f,4.12f,Ink,2.5f);
            Path({{0,-13},{0,0}}, Ink, 2.6f, P);
        }
    }
};
}

int32 SSurveyTitle::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
    FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool Enabled) const
{
    auto Shot = Scene.Pin();
    if (!Shot) return Layer;
    const FTitleLayout L(Geometry);
    const FVector2f Size(Geometry.GetLocalSize());
    if (Sky.IsValid()) FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), &SkyBrush);
    // The scrim stays behind the entire composition. Button interiors have no fill.
    auto Shade = [](float X, float Y, float A)
    {
        return FSlateGradientStop(FVector2f(X,Y), FLinearColor(.002f,.007f,.017f,A));
    };
    const float Edge = L.Left * L.Scale;
    const float Span = (bSettings ? 455.f : 365.f) * L.Scale;
    FSlateDrawElement::MakeGradient(Out, Layer+1, Geometry.ToPaintGeometry(),
        { Shade(0,0,.95f), Shade(Edge,0,.88f), Shade(Edge+Span*.78f,0,.77f),
          Shade(Edge+Span*1.5f,0,.22f), Shade(Edge+Span*2.f,0,0.f) }, Orient_Vertical);
    FSlateDrawElement::MakeGradient(Out, Layer+2, Geometry.ToPaintGeometry(),
        { Shade(0,0,.08f), Shade(0,Size.Y*.67f,.01f), Shade(0,Size.Y,.78f) }, Orient_Horizontal);
    const FTitleArt Art { Geometry, Out, Layer+3, L };
    Art.Wordmark(Shot->Seconds);
    if (!bSettings)
    {
        const TCHAR* Labels[] = {bContinue?TEXT("继续游戏"):TEXT("开始游戏"), TEXT("画面设置"), TEXT("退出游戏")};
        const TCHAR* English[] = {bContinue?TEXT("CONTINUE"):TEXT("START"), TEXT("GRAPHICS"), TEXT("EXIT")};
        for (int I=0; I<3; ++I)
        {
            const auto R = L.Button(I,false);
            const float CY = (R.Top+R.Bottom)*.5f;
            const FLinearColor Tint = Focus==I ? Brass : Aqua;
            Art.Button(R, Focus==I, Pressed==I);
            Art.Icon({R.Left+38,CY}, I, Tint);
            Art.Path({{R.Left+74,CY-12},{R.Left+74,CY+12}}, Tint.CopyWithNewOpacity(.6f), 1.2f);
            Art.Text(Labels[I], R.Left+99, CY-1, 19, Paper, 0, 140);
            Art.Text(English[I], R.Right-23, CY, 10.5f, Tint, 1, 135, true);
        }
    }
    else
    {
        const TCHAR* Labels[] = {TEXT("画面质量"),TEXT("渲染比例"),TEXT("垂直同步"),TEXT("帧率上限"),TEXT("应用"),TEXT("返回")};
        const TCHAR* Presets[] = {TEXT("低"),TEXT("中"),TEXT("高"),TEXT("极高"),TEXT("影视级")};
        const FString Values[] = {Quality<0?TEXT("自定义"):Presets[Quality],
            RenderScale ? FString::Printf(TEXT("%d%%"),RenderScale) : FString(TEXT("自动")),
            bVSync?TEXT("开"):TEXT("关"), Limit>0?FString::Printf(TEXT("%d FPS"),Limit):FString(TEXT("不限"))};
        Art.Text(TEXT("画面设置"), L.Left, L.Height*.395f-43.f, 20, Paper, 0, 130);
        Art.Text(TEXT("GRAPHICS"), L.Left+420, L.Height*.395f-42.f, 11, Aqua, 1, 200, true);
        for (int I=0; I<6; ++I)
        {
            const auto R = L.Button(I,true);
            const float Y = (R.Top+R.Bottom)*.5f;
            const FLinearColor Tint = Focus==I ? Brass : Aqua;
            Art.Button(R, Focus==I, Pressed==I);
            if (I>=4) Art.Text(Labels[I],(R.Left+R.Right)*.5f,Y-1,17,Paper,.5f,120);
            else
            {
                Art.Text(Labels[I],R.Left+25,Y-1,16,Paper,0,75);
                Art.Text(Values[I],R.Right-103,Y-1,16,Paper,.5f);
                for (float Sign : {-1.f,1.f})
                {
                    const float X = R.Right-103+Sign*75;
                    Art.Path({{X,Y-6},{X+Sign*6,Y},{X,Y+6}},Tint,2.4f);
                }
            }
        }
    }

    const bool System = Shot->Blend() >= .5;
    const float X = L.Width - L.Left*.74f, Y = L.Height - 68.f;
    if (!VersionLabel.IsEmpty())
        Art.Text(VersionLabel, L.Left, Y, 12, Paper.CopyWithNewOpacity(.78f), 0, 115);
    const float Progress = FMath::Fmod(Shot->Seconds + Shot->Dissolve*.5, Shot->Shot)/Shot->Shot;
    Art.Text(System?TEXT("FARSTAR  /  STELLAR SYSTEM"):TEXT("MERIDIAN  /  ORBITAL STATION"),
        X, Y-16, 11.5f, Paper, 1, 175, true);
    for (int I=0; I<2; ++I)
    {
        const float A = X-248+I*129.f;
        Art.Path({{A,Y+9},{A+119,Y+9}},Paper.CopyWithNewOpacity(.35f),1.6f);
        if (I==int(System))
            Art.Path({{A,Y+9},{A+119*Progress,Y+9}},Brass,3.f);
    }
    return Layer+4;
}
