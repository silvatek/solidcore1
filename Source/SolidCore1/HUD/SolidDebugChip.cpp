#include "HUD/SolidDebugChip.h"

#include "HUD/SolidHudTheme.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace SolidDebugChipPrivate
{
	static FSlateFontInfo ChipFont()
	{
		if (GEngine && GEngine->GetSmallFont())
		{
			return GEngine->GetSmallFont()->GetLegacySlateFontInfo();
		}
		return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10);
	}
}

ESlateVisibility USolidDebugChip::HudVisibility()
{
	return ESlateVisibility::HitTestInvisible;
}

TSharedRef<SWidget> USolidDebugChip::RebuildWidget()
{
	const SolidHudTheme::FDebugPanel Panel = SolidHudTheme::DebugPanel();
	ChipBrush = MakeShared<FSlateRoundedBoxBrush>(Panel.Fill, Panel.CornerRadius);
	return SNew(SBorder)
		.Visibility(EVisibility::HitTestInvisible)
		.BorderImage(ChipBrush.Get())
		.BorderBackgroundColor(FLinearColor::White)
		.Padding(FMargin(6.f, 3.f))
		[
			SAssignNew(LineBox, SVerticalBox)
		];
}

void USolidDebugChip::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(HudVisibility());
}

void USolidDebugChip::Refresh(const TArray<FString>& Lines)
{
	if (!LineBox.IsValid())
	{
		return;
	}

	LineBox->ClearChildren();
	const SolidHudTheme::FDebugPanel Panel = SolidHudTheme::DebugPanel();
	const FSlateFontInfo Font = SolidDebugChipPrivate::ChipFont();
	for (const FString& Line : Lines)
	{
		LineBox->AddSlot()
			.AutoHeight()
			.Padding(FMargin(10.f, 1.f))
			[
				SNew(STextBlock)
				.Visibility(EVisibility::HitTestInvisible)
				.Font(Font)
				.ColorAndOpacity(Panel.Ink)
				.Text(FText::FromString(Line))
			];
	}
}
