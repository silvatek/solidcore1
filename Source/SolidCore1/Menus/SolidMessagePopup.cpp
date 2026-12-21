#include "SolidMessagePopup.h"

#include "Engine/World.h"
#include "SolidGameMode.h"
#include "UI/SolidUiTheme.h"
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

void FSolidMessagePopup::Show(const TCHAR* InMessageId, const TCHAR* Text, UWorld* LiveWorld)
{
	World = LiveWorld;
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

FSolidPanelResult FSolidMessagePopup::Confirm(UWorld* LiveWorld)
{
	(void)LiveWorld;
	FSolidPanelResult Result;
	Result.bHideSelf = IsOpen();
	return Result;
}

void FSolidMessagePopup::Close()
{
	const FString ClosedId = MessageId;
	const bool bWasOpen = IsOpen();
	UWorld* LiveWorld = World.Get();
	FSolidUiPanel::Close();
	MessageId.Reset();
	MessageText.Reset();
	Widget.Reset();
	CloseButton.Reset();
	World.Reset();
	if (bWasOpen && !ClosedId.IsEmpty() && LiveWorld)
	{
		if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->NoteMessageClosed(*ClosedId);
		}
	}
}

void FSolidMessagePopup::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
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
