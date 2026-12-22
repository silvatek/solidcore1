#include "SolidFurnishingColumn.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HUD/SolidPointer.h"
#include "Player/SolidClickMove.h"
#include "SolidGameMode.h"
#include "Strongholds/Actors/SolidStrongholdInterior.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "Styling/CoreStyle.h"
#include "UI/SolidUiTheme.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"

bool FSolidFurnishingColumn::IsOverlay() const
{
	return false;
}

bool FSolidFurnishingColumn::Refresh(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !IsOpen())
	{
		return false;
	}
	SetIndex(GameMode->FurnishingBrowserHighlight());
	return false;
}

bool FSolidFurnishingColumn::HandleArrangeSignClick(
	const FSolidMouseInfo& Mouse,
	UWorld* LiveWorld,
	const bool bOverlay)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return false;
	}
	for (TActorIterator<ASolidStrongholdInterior> Interior(LiveWorld); Interior; ++Interior)
	{
		const int32 Count = Interior->ArrangeSignCount();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const UStaticMeshComponent* Plate = Interior->GetArrangeSignPlate(Index);
			if (!Plate)
			{
				continue;
			}
			const FBox Box = Plate->CalcBounds(Plate->GetComponentTransform()).GetBox();
			if (SolidPointer::RayHitsBox(Mouse.Origin, Mouse.Direction, Box, SolidClickMove::MaxRayCm))
			{
				GameMode->ToggleArrangeFurniture(bOverlay);
				return true;
			}
		}
	}
	return false;
}

bool FSolidFurnishingColumn::HandleArrangeClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->IsArrangingFurniture())
	{
		return false;
	}
	GameMode->UpdateArrangePointer(Mouse.Origin, Mouse.Direction, true);
	int32 Row = INDEX_NONE;
	if (Mouse.bHasMouse && IsOpen() && SelectAt(Mouse.Absolute.X, Mouse.Absolute.Y))
	{
		Row = GetIndex();
	}
	if (Row != INDEX_NONE)
	{
		GameMode->LiftFurnishingCatalog(Row);
	}
	else
	{
		GameMode->ConfirmArrangeFurniture();
	}
	return true;
}

void FSolidFurnishingColumn::BuildWidget()
{
	BuildList();
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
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
