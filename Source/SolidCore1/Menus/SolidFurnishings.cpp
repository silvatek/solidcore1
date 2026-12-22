#include "SolidFurnishings.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HUD/SolidPointer.h"
#include "Player/SolidClickMove.h"
#include "SolidGameMode.h"
#include "UI/SolidUiLook.h"
#include "UI/SolidUiManager.h"
#include "Strongholds/Actors/SolidStrongholdInterior.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "Styling/CoreStyle.h"
#include "UI/SolidUiTheme.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

bool FSolidFurnishings::IsOverlay() const
{
	return false;
}

void FSolidFurnishings::AfterShow(UWorld* LiveWorld)
{
	ShownWorld = LiveWorld;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	if (!GameMode->StartArrangeFurniture(GameMode->GetUiManager().IsOverlaid()))
	{
		Close();
	}
}

void FSolidFurnishings::Close()
{
	FSolidUiPanel::Close();
	UWorld* LiveWorld = ShownWorld.Get();
	ShownWorld.Reset();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (GameMode)
	{
		GameMode->LeaveArrangeFurniture();
	}
}

bool FSolidFurnishings::Refresh(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !IsOpen())
	{
		return false;
	}
	SetIndex(GameMode->FurnishingBrowserHighlight());
	const TCHAR* HeldName = GameMode->HeldFurnishingName();
	ShowSelectedItem(HeldName && HeldName[0] != 0 ? FString(HeldName) : FString(TEXT("Nothing selected")));
	return false;
}

void FSolidFurnishings::ShowSelectedItem(const FString& Label)
{
	SelectedItemText = Label;
	if (SelectedItemLine.IsValid())
	{
		SelectedItemLine->SetText(FText::FromString(SelectedItemText));
	}
}

bool FSolidFurnishings::IsLaunchClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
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
				if (IsOpen())
				{
					GameMode->GetUiManager().Hide();
					return false;
				}
				return true;
			}
		}
	}
	return false;
}

bool FSolidFurnishings::HandleArrangeClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->IsArrangingFurniture())
	{
		return false;
	}
	GameMode->UpdateArrangePointer(Mouse.Origin, Mouse.Direction, true);
	if (Mouse.bHasMouse && IsOpen() && CloseContains(Mouse.Absolute.X, Mouse.Absolute.Y))
	{
		RequestClose();
		return true;
	}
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
	Refresh(LiveWorld);
	return true;
}

void FSolidFurnishings::BuildWidget()
{
	BuildList();
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TSharedRef<SButton> Close = SolidUiLook::SelectedButton(
		CloseLabel,
		FOnClicked::CreateLambda([this]()
		{
			RequestClose();
			return FReply::Handled();
		}));
	CloseButton = Close;
	SelectedItemLine = SolidUiLook::Line(SelectedItemText, Palette.Ink, SolidUiLook::Font());
	TSharedRef<SVerticalBox> SelectedItem = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 4.f))
		[
			SolidUiLook::Line(TEXT("Selected item"), Palette.Title, SolidUiLook::TitleFont())
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SelectedItemLine.ToSharedRef()
		];
	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(White)
			.BorderBackgroundColor(Palette.Bronze)
			.Padding(FMargin(4.f))
			[
				SNew(SBorder)
				.Visibility(EVisibility::HitTestInvisible)
				.BorderImage(White)
				.BorderBackgroundColor(Palette.Fill)
				.Padding(FMargin(8.f))
				[
					SelectedItem
				]
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			Rows.ToSharedRef()
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(FMargin(0.f, 12.f, 0.f, 0.f))
		[
			SNew(SBox)
			.MinDesiredWidth(96.f)
			.HeightOverride(36.f)
			[
				Close
			]
		];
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
					Body
				]
			]
		];
}

int32 FSolidFurnishings::GetRowCount() const
{
	return SolidStrongholdFurniture::FurnitureCatalogue().Num();
}

FString FSolidFurnishings::GetRowLabel(const int32 Row) const
{
	const TArray<SolidStrongholdFurniture::FItem>& Catalog = SolidStrongholdFurniture::FurnitureCatalogue();
	if (!Catalog.IsValidIndex(Row))
	{
		return FString();
	}
	return Catalog[Row].Name;
}
