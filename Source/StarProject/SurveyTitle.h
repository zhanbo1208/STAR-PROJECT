#pragma once
#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "Materials/MaterialInstanceDynamic.h"

class SSurveyTitle final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SSurveyTitle) {}
        SLATE_ARGUMENT(TWeakPtr<struct FSurveyTitleScene>, Scene)
        SLATE_ARGUMENT(APlayerController*, Controller)
        SLATE_ARGUMENT(bool, CanContinue)
        SLATE_EVENT(FSimpleDelegate, OnStart)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual void Tick(const FGeometry& Geometry, double Now, float Delta) override;
    virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1280., 720.); }
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool Enabled) const override;
private:
    friend class FSurveyTitleTest;
    TWeakPtr<FSurveyTitleScene> Scene;
    TWeakObjectPtr<APlayerController> Controller;
    TStrongObjectPtr<UMaterialInstanceDynamic> Sky;
    FSlateBrush SkyBrush;
    FSimpleDelegate Start;
    FString VersionLabel;
    bool bContinue = false;
    bool bSettings = false;
    int Focus = 0, Pressed = INDEX_NONE;
    int Quality = 0, RenderScale = 100, Limit = 0;
    bool bVSync = false;
    void Activate(int Row, int Direction = 1);
    int Hit(const FGeometry& Geometry, const FPointerEvent& Event) const;
};
