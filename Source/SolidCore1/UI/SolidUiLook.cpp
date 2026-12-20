#include "SolidUiLook.h"

#include "HUD/SolidHudTheme.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

FSlateFontInfo SolidUiLook::Font()
{
	return FCoreStyle::GetDefaultFontStyle("Regular", 12);
}

FSlateFontInfo SolidUiLook::TitleFont()
{
	return FCoreStyle::GetDefaultFontStyle("Regular", 14);
}

TSharedRef<STextBlock> SolidUiLook::Line(const FString& Text, const FLinearColor& Color, const FSlateFontInfo& LineFont)
{
	return SNew(STextBlock)
		.Text(FText::FromString(Text.IsEmpty() ? TEXT(" ") : Text))
		.Font(LineFont)
		.ColorAndOpacity(Color);
}

namespace
{
	TSharedRef<SWidget> PaddedLine(const FString& Text, const FLinearColor& TextColor, const FLinearColor& Fill)
	{
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		return SNew(SBorder)
			.BorderImage(White)
			.BorderBackgroundColor(Fill)
			.Padding(FMargin(8.f, 2.f))
			[
				SolidUiLook::Line(Text, TextColor, SolidUiLook::Font())
			];
	}
}

TSharedRef<SWidget> SolidUiLook::SelectedLine(const FString& Text)
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	return PaddedLine(Text, Palette.Fill, Palette.Title);
}

TSharedRef<SWidget> SolidUiLook::UnselectedLine(const FString& Text, const FLinearColor& Color)
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	return PaddedLine(Text, Color, Palette.Fill);
}

TSharedRef<SButton> SolidUiLook::SelectedButton(const FString& Label, FOnClicked Clicked)
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	return SNew(SButton)
		.ButtonColorAndOpacity(Palette.Bronze)
		.ContentPadding(FMargin(24.f, 8.f))
		.ClickMethod(EButtonClickMethod::MouseDown)
		.OnClicked(Clicked)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Label))
			.Font(Font())
			.ColorAndOpacity(Palette.Fill)
			.Justification(ETextJustify::Center)
		];
}

TSharedRef<SButton> SolidUiLook::UnselectedButton(const FString& Label, FOnClicked Clicked)
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	return SNew(SButton)
		.ButtonColorAndOpacity(Palette.Fill)
		.ContentPadding(FMargin(24.f, 8.f))
		.ClickMethod(EButtonClickMethod::MouseDown)
		.OnClicked(Clicked)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Label))
			.Font(Font())
			.ColorAndOpacity(Palette.Ink)
			.Justification(ETextJustify::Center)
		];
}

TSharedRef<SButton> SolidUiLook::DisabledButton(const FString& Label)
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	return SNew(SButton)
		.IsEnabled(false)
		.ButtonColorAndOpacity(FLinearColor(Palette.Bronze.R, Palette.Bronze.G, Palette.Bronze.B, 0.4f))
		.ContentPadding(FMargin(24.f, 8.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(Label))
			.Font(Font())
			.ColorAndOpacity(FLinearColor(Palette.Ink.R, Palette.Ink.G, Palette.Ink.B, 0.4f))
			.Justification(ETextJustify::Center)
		];
}

TSharedRef<SWidget> SolidUiLook::MenuPanel(const TSharedRef<SWidget>& Body)
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	const SolidHudTheme::FFrame Frame = SolidHudTheme::MenuFrame();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

	return SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(White)
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.72f))
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.Visibility(EVisibility::SelfHitTestInvisible)
			.BorderImage(White)
			.BorderBackgroundColor(Palette.Bronze)
			.Padding(FMargin(Frame.Outer))
			[
				SNew(SBorder)
				.Visibility(EVisibility::SelfHitTestInvisible)
				.BorderImage(White)
				.BorderBackgroundColor(Palette.Recess)
				.Padding(FMargin(Frame.Gap))
				[
					SNew(SBorder)
					.Visibility(EVisibility::SelfHitTestInvisible)
					.BorderImage(White)
					.BorderBackgroundColor(Palette.Bronze)
					.Padding(FMargin(Frame.Inner))
					[
						SNew(SBorder)
						.Visibility(EVisibility::SelfHitTestInvisible)
						.BorderImage(White)
						.BorderBackgroundColor(Palette.Fill)
						.Padding(FMargin(22.f))
						[
							Body
						]
					]
				]
			]
		];
}

bool SolidUiLook::Contains(const TSharedPtr<SWidget>& Widget, const float X, const float Y)
{
	if (!Widget.IsValid())
	{
		return false;
	}
	const FGeometry& Geometry = Widget->GetCachedGeometry();
	const FVector2D Local = Geometry.AbsoluteToLocal(FVector2D(X, Y));
	const FVector2D Size = Geometry.GetLocalSize();
	return Local.X >= 0.f && Local.Y >= 0.f && Local.X <= Size.X && Local.Y <= Size.Y;
}
