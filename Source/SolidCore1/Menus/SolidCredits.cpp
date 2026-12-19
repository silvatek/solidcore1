#include "SolidCredits.h"

#include "HUD/SolidHudTheme.h"
#include "UI/SolidUiLook.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

void SolidCredits::CollectLines(TArray<FString>& OutLines)
{
	OutLines.Reset();
	OutLines.Add(TEXT("Credits"));
	OutLines.Add(TEXT(""));
	OutLines.Add(TEXT("SolidCore1"));
	OutLines.Add(FString::Printf(TEXT("Author  %s"), ProjectAuthor));
	OutLines.Add(FString::Printf(TEXT("Built with %s"), BuiltWith));
	OutLines.Add(TEXT(""));
	OutLines.Add(EngineNotice);
	OutLines.Add(EngineTrademark);
	OutLines.Add(EngineTrademarkPlace);
	OutLines.Add(EngineCopyright);
	OutLines.Add(EngineDisclaimer);
	OutLines.Add(TEXT(""));
	OutLines.Add(TEXT("Fab assets"));
	OutLines.Add(FString::Printf(TEXT("Viking  %s"), VikingCreator));
	OutLines.Add(FString::Printf(TEXT("  %s"), VikingLicense));
	OutLines.Add(FString::Printf(TEXT("  %s"), VikingListing));
	OutLines.Add(FString::Printf(TEXT("025 Grass  %s"), GrassCreator));
	OutLines.Add(FString::Printf(TEXT("  %s"), GrassLicense));
	OutLines.Add(FString::Printf(TEXT("  %s"), CcByLicense));
	OutLines.Add(FString::Printf(TEXT("  %s"), GrassListing));
	OutLines.Add(FString::Printf(TEXT("  %s"), GrassChanges));
	OutLines.Add(FString::Printf(TEXT("Velociraptor  %s"), VelociraptorCreator));
	OutLines.Add(FString::Printf(TEXT("  %s"), VelociraptorLicense));
	OutLines.Add(FString::Printf(TEXT("  %s"), VelociraptorListing));
	OutLines.Add(FString::Printf(TEXT("Stylized Environment  %s"), StylizedEnvironmentCreator));
	OutLines.Add(FString::Printf(TEXT("  %s"), StylizedEnvironmentLicense));
	OutLines.Add(FString::Printf(TEXT("  %s"), CcByLicense));
	OutLines.Add(FString::Printf(TEXT("  %s"), StylizedEnvironmentListing));
	OutLines.Add(TEXT(""));
	OutLines.Add(ToggleHint);
}

void FSolidCredits::BuildWidget()
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();

	TArray<FString> Lines;
	SolidCredits::CollectLines(Lines);

	TSharedRef<SVerticalBox> LineBox = SNew(SVerticalBox);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FString& Line = Lines[Index];
		FLinearColor Color = Palette.Ink;
		FSlateFontInfo LineFont = SolidUiLook::Font();
		if (Index == 0)
		{
			Color = Palette.Title;
			LineFont = SolidUiLook::TitleFont();
		}
		else if (Line.StartsWith(TEXT("Fab assets")) || Line.StartsWith(TEXT("SolidCore1"))
			|| Line.StartsWith(TEXT("F10")))
		{
			Color = Palette.Hint;
		}

		LineBox->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, 0.f, 0.f, 4.f))
			[
				SolidUiLook::Line(Line, Color, LineFont)
			];
	}

	TSharedRef<SButton> Close = SolidUiLook::SelectedButton(
		SolidCredits::CloseLabel,
		FOnClicked::CreateLambda([this]()
		{
			RequestClose();
			return FReply::Handled();
		}));
	CloseButton = Close;

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			LineBox
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(FMargin(0.f, 16.f, 0.f, 0.f))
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
