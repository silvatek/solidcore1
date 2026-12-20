#include "SolidMessagePopup.h"

#include "HUD/SolidHudTheme.h"
#include "Styling/CoreStyle.h"
#include "UI/SolidUiLook.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

const FString& FSolidMessagePopup::GetText() const
{
	return MessageText;
}

const FString& FSolidMessagePopup::GetId() const
{
	return MessageId;
}

void FSolidMessagePopup::Show(const TCHAR* InMessageId, const TCHAR* Text)
{
	MessageId = InMessageId ? InMessageId : TEXT("");
	MessageText = Text ? Text : TEXT("");
	if (MessageText.IsEmpty())
	{
		Close();
		return;
	}
	Widget.Reset();
	FSolidUiPanel::Open();
	BuildWidget();
}

void FSolidMessagePopup::Close()
{
	FSolidUiPanel::Close();
	MessageId.Reset();
	MessageText.Reset();
	Widget.Reset();
	CloseButton.Reset();
}

void FSolidMessagePopup::BuildWidget()
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	const int32 FontSize = FMath::RoundToInt(12.f * TextScale);
	const FSlateFontInfo MessageFont = FCoreStyle::GetDefaultFontStyle("Regular", FontSize);

	TSharedRef<SButton> Close = SolidUiLook::SelectedButton(
		CloseLabel,
		FOnClicked::CreateLambda([this]()
		{
			RequestClose();
			return FReply::Handled();
		}));
	CloseButton = Close;

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 16.f))
		[
			SolidUiLook::Line(MessageText, Palette.Title, MessageFont)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		[
			SNew(SBox)
			.MinDesiredWidth(96.f)
			.HeightOverride(36.f)
			[
				Close
			]
		];

	Widget = SolidUiLook::MenuPanel(Body);
}
