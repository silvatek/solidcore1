#include "SolidFurnishingColumn.h"

#include "HUD/SolidHudTheme.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"

bool FSolidFurnishingColumn::IsOverlay() const
{
	return false;
}

void FSolidFurnishingColumn::BuildWidget()
{
	BuildList();
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	Widget = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Center)
		.Padding(FMargin(28.f))
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(White)
			.BorderBackgroundColor(Palette.Bronze)
			.Padding(FMargin(8.f))
			[
				SNew(SBorder)
				.Visibility(EVisibility::HitTestInvisible)
				.BorderImage(White)
				.BorderBackgroundColor(Palette.Fill)
				.Padding(FMargin(8.f))
				[
					Rows.ToSharedRef()
				]
			]
		];
}

int32 FSolidFurnishingColumn::GetRowCount() const
{
	return SolidStrongholdFurniture::FurnitureCatalogue().Num();
}

FString FSolidFurnishingColumn::GetRowLabel(const int32 Row) const
{
	const TArray<SolidStrongholdFurniture::FItem>& Catalog = SolidStrongholdFurniture::FurnitureCatalogue();
	if (!Catalog.IsValidIndex(Row))
	{
		return FString();
	}
	return Catalog[Row].Name;
}
