#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Input/Reply.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

/**
 * The shared menu look: the dim overlay, the oak board in the bronze binding,
 * a line of text, and the selected button.
 */
namespace SolidUiLook
{
	FSlateFontInfo Font();
	FSlateFontInfo TitleFont();

	TSharedRef<STextBlock> Line(const FString& Text, const FLinearColor& Color, const FSlateFontInfo& LineFont);

	TSharedRef<SButton> SelectedButton(const FString& Label, FOnClicked Clicked);

	/** Dims the screen and centres Body on the oak menu frame. */
	TSharedRef<SWidget> MenuPanel(const TSharedRef<SWidget>& Body);

	bool Contains(const TSharedPtr<SWidget>& Widget, float X, float Y);

	/** The button in this tree whose label is Text. */
	TSharedPtr<SWidget> FindButton(const TSharedPtr<SWidget>& Widget, const FString& Text);
}
