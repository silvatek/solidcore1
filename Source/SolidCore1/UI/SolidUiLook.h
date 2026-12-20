#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Input/Reply.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

/**
 * The shared menu look: the dim overlay, the oak board in the bronze binding,
 * a line of text, the selected button, the unselected button, and the disabled button.
 */
namespace SolidUiLook
{
	FSlateFontInfo Font();
	FSlateFontInfo TitleFont();

	TSharedRef<STextBlock> Line(const FString& Text, const FLinearColor& Color, const FSlateFontInfo& LineFont);

	/** A menu line with the title fill behind dark text. */
	TSharedRef<SWidget> SelectedLine(const FString& Text);

	/** The same padded line, with this text colour on the oak fill. */
	TSharedRef<SWidget> UnselectedLine(const FString& Text, const FLinearColor& Color);

	TSharedRef<SButton> SelectedButton(const FString& Label, FOnClicked Clicked);

	/** The same button shape, with ink text on the oak fill. */
	TSharedRef<SButton> UnselectedButton(const FString& Label, FOnClicked Clicked);

	/** The same button, dimmed, and it does not take a click. */
	TSharedRef<SButton> DisabledButton(const FString& Label);

	/** Dims the screen and centres Body on the oak menu frame. */
	TSharedRef<SWidget> MenuPanel(const TSharedRef<SWidget>& Body);

	bool Contains(const TSharedPtr<SWidget>& Widget, float X, float Y);
}
