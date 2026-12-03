#pragma once

#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

namespace SurveyTestUI
{
inline TSharedPtr<SButton> FindButton(TSharedRef<SWidget> Widget,const FString& Label,TSharedPtr<SButton> Owner={})
{
    if(Widget->GetType()==TEXT("SButton"))Owner=StaticCastSharedRef<SButton>(Widget);
    if(Owner && Widget->GetType()==TEXT("STextBlock") && StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString().StartsWith(Label))return Owner;
    auto* Children=Widget->GetChildren();
    for(int I=0;I<Children->Num();++I)
        if(auto B=FindButton(Children->GetChildAt(I),Label,Owner))return B;
    return {};
}
}
