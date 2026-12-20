#include "HUD/SolidBattlePlanChip.h"

#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidSquad.h"
#include "HUD/SolidHudTheme.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace SolidBattlePlanChipPrivate
{
	static FString FormatSlotLine(const int32 SlotIndex, const FSolidBattlePlan* Plan)
	{
		const int32 KeyNumber = SlotIndex + 1;
		if (Plan)
		{
			return FString::Printf(TEXT("F%d  %s"), KeyNumber, *Plan->Name);
		}
		return FString::Printf(TEXT("F%d  —"), KeyNumber);
	}

	static FSlateFontInfo ChipFont()
	{
		if (GEngine && GEngine->GetSmallFont())
		{
			return GEngine->GetSmallFont()->GetLegacySlateFontInfo();
		}
		return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10);
	}
}

ESlateVisibility USolidBattlePlanChip::HudVisibility()
{
	return ESlateVisibility::HitTestInvisible;
}

TSharedRef<SWidget> USolidBattlePlanChip::RebuildWidget()
{
	const SolidHudTheme::FHudChip Chip = SolidHudTheme::HudChip();
	ChipBrush = MakeShared<FSlateRoundedBoxBrush>(Chip.Fill, Chip.CornerRadius);
	return SNew(SBorder)
		.Visibility(EVisibility::HitTestInvisible)
		.BorderImage(ChipBrush.Get())
		.BorderBackgroundColor(FLinearColor::White)
		.Padding(FMargin(6.f, 3.f))
		[
			SAssignNew(LineBox, SVerticalBox)
		];
}

void USolidBattlePlanChip::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(HudVisibility());
}

void USolidBattlePlanChip::Refresh(const USolidSquad* Squad)
{
	if (!LineBox.IsValid())
	{
		return;
	}

	LineBox->ClearChildren();

	const SolidHudTheme::FHudChip Chip = SolidHudTheme::HudChip();
	const FSlateFontInfo Font = SolidBattlePlanChipPrivate::ChipFont();
	const FLinearColor Filled = Chip.Ink;
	const FLinearColor Empty(Chip.Ink.R, Chip.Ink.G, Chip.Ink.B, 0.45f);
	const int32 ActiveSlot = Squad ? Squad->GetActiveAssignedSlot() : INDEX_NONE;
	const int32 SlotCount = SolidBattleFormationSlots::MaxAssignedBattlePlans;

	LineBox->AddSlot()
		.AutoHeight()
		.Padding(FMargin(10.f, 1.f))
		[
			SNew(STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Font(Font)
			.ColorAndOpacity(Filled)
			.Text(FText::FromString(TEXT("Battle Plans")))
		];

	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		const FSolidBattlePlan* Plan = Squad ? Squad->GetAssignedBattlePlan(SlotIndex) : nullptr;
		const bool bFilled = Plan != nullptr;
		const bool bActive = bFilled && SlotIndex == ActiveSlot;
		const FString Body = SolidBattlePlanChipPrivate::FormatSlotLine(SlotIndex, Plan);
		const FString Line = bActive ? FString::Printf(TEXT("> %s"), *Body) : FString::Printf(TEXT("  %s"), *Body);

		LineBox->AddSlot()
			.AutoHeight()
			.Padding(FMargin(4.f, 1.f))
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBorder)
					.Visibility(EVisibility::HitTestInvisible)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(bActive
						? FLinearColor(Chip.Ink.R, Chip.Ink.G, Chip.Ink.B, 0.18f)
						: FLinearColor(0.f, 0.f, 0.f, 0.f))
					.Padding(FMargin(6.f, 1.f))
					[
						SNew(STextBlock)
						.Visibility(EVisibility::HitTestInvisible)
						.Font(Font)
						.ColorAndOpacity(bFilled ? Filled : Empty)
						.Text(FText::FromString(Line))
					]
				]
			];
	}
}
