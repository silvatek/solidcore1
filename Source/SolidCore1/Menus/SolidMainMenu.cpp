#include "SolidMainMenu.h"
#include "Company/SolidSquadBuilder.h"
#include "Game/SolidGameState.h"
#include "HUD/SolidHudTheme.h"
#include "Playthrough/SolidAutoPlaythrough.h"
#include "UI/SolidUiLook.h"
#include "Widgets/SBoxPanel.h"

void SolidMainMenu::CollectEntries(TArray<FSolidMainMenuEntry>& OutEntries)
{
	OutEntries.Reset();
	OutEntries.Add({ ESolidMainMenuItem::UsePortal, TEXT("Use portal") });
	OutEntries.Add({ ESolidMainMenuItem::Journal, TEXT("Journal") });
	OutEntries.Add({ ESolidMainMenuItem::BuildSquad, TEXT("Build squad") });
	OutEntries.Add({ ESolidMainMenuItem::CharacterEditor, TEXT("Character editor") });
	for (int32 Index = 0; Index < FSolidAutoPlaythrough::ScriptsCount; ++Index)
	{
		const FSolidAutoPlaythrough::FScript& Script = FSolidAutoPlaythrough::Scripts[Index];
		if (!Script.bOnMenu || !Script.Name)
		{
			continue;
		}
		OutEntries.Add({ ESolidMainMenuItem::AutoPlaythrough, Script.Name });
	}
	OutEntries.Add({ ESolidMainMenuItem::Credits, TEXT("Credits") });
	OutEntries.Add({ ESolidMainMenuItem::ExitGame, TEXT("Exit Game") });
}

int32 SolidMainMenu::EntryCount()
{
	TArray<FSolidMainMenuEntry> Entries;
	CollectEntries(Entries);
	return Entries.Num();
}

bool SolidMainMenu::FindEntry(const int32 Index, FSolidMainMenuEntry& OutEntry)
{
	TArray<FSolidMainMenuEntry> Entries;
	CollectEntries(Entries);
	if (!Entries.IsValidIndex(Index))
	{
		return false;
	}
	OutEntry = Entries[Index];
	return true;
}

ESolidMainMenuAction SolidMainMenu::ActionForItem(const ESolidMainMenuItem Item)
{
	switch (Item)
	{
	case ESolidMainMenuItem::UsePortal:
		return ESolidMainMenuAction::OpenPortal;
	case ESolidMainMenuItem::Journal:
		return ESolidMainMenuAction::ShowJournal;
	case ESolidMainMenuItem::BuildSquad:
		return ESolidMainMenuAction::OpenSquad;
	case ESolidMainMenuItem::CharacterEditor:
		return ESolidMainMenuAction::OpenCharacterEditor;
	case ESolidMainMenuItem::AutoPlaythrough:
		return ESolidMainMenuAction::StartAutoPlaythrough;
	case ESolidMainMenuItem::DebugShot:
		return ESolidMainMenuAction::TakeDebugShot;
	case ESolidMainMenuItem::Credits:
		return ESolidMainMenuAction::ShowCredits;
	case ESolidMainMenuItem::ExitGame:
		return ESolidMainMenuAction::Quit;
	default:
		return ESolidMainMenuAction::None;
	}
}

int32 SolidMainMenu::WrapIndex(const int32 Index, const int32 Delta)
{
	const int32 Count = EntryCount();
	if (Count <= 0)
	{
		return 0;
	}

	int32 Wrapped = (Index + Delta) % Count;
	if (Wrapped < 0)
	{
		Wrapped += Count;
	}
	return Wrapped;
}

bool SolidMainMenu::CanOpen(const FSolidMainMenuEntry& Entry, const int32 MaxSquadSize, const USolidGameState* State)
{
	if (Entry.Item == ESolidMainMenuItem::BuildSquad)
	{
		return SolidSquadBuilder::CanOpen(MaxSquadSize);
	}
	if (Entry.Item == ESolidMainMenuItem::AutoPlaythrough)
	{
		if (!State)
		{
			return true;
		}
		for (int32 ScriptIndex = 0; ScriptIndex < FSolidAutoPlaythrough::ScriptsCount; ++ScriptIndex)
		{
			const FSolidAutoPlaythrough::FScript& Script = FSolidAutoPlaythrough::Scripts[ScriptIndex];
			if (Script.Name && Entry.Label == Script.Name)
			{
				return FSolidAutoPlaythrough::CanStart(*State, ScriptIndex);
			}
		}
		return false;
	}
	return true;
}

int32 FSolidMainMenu::GetIndex() const
{
	return Index;
}

void FSolidMainMenu::Toggle()
{
	if (IsOpen())
	{
		Close();
		return;
	}
	Open();
	Index = 0;
}

void FSolidMainMenu::BuildWidget()
{
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	Rows = SNew(SVerticalBox);
	Rows->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SolidUiLook::Line(TEXT("Main Menu"), Palette.Title, SolidUiLook::TitleFont())
		];
	RefreshRows();
	Widget = SolidUiLook::MenuPanel(Rows.ToSharedRef());
}

void FSolidMainMenu::RefreshRows()
{
	if (!Rows.IsValid())
	{
		return;
	}
	while (Rows->NumSlots() > 1)
	{
		Rows->RemoveSlot(Rows->GetSlot(1).GetWidget());
	}
	RowWidgets.Reset();

	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	for (int32 Row = 0; Row < Entries.Num(); ++Row)
	{
		const FString Label = FString::Printf(TEXT("%d %s"), Row + 1, *Entries[Row].Label);
		const bool bCanOpen = !bAvailabilitySet || SolidMainMenu::CanOpen(Entries[Row], MaxSquadSize, State);
		TSharedPtr<SWidget> RowWidget;
		if (bCanOpen && Row == Index)
		{
			RowWidget = SolidUiLook::SelectedLine(Label);
		}
		else
		{
			RowWidget = SolidUiLook::Line(Label, bCanOpen ? Palette.Ink : Palette.Hint, SolidUiLook::Font());
		}
		RowWidgets.Add(RowWidget);
		Rows->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, 0.f, 0.f, 4.f))
			[
				RowWidget.ToSharedRef()
			];
	}
}

bool FSolidMainMenu::SelectAt(const float X, const float Y)
{
	for (int32 Row = 0; Row < RowWidgets.Num(); ++Row)
	{
		if (SolidUiLook::Contains(RowWidgets[Row], X, Y))
		{
			SetIndex(Row);
			return true;
		}
	}
	return false;
}

void FSolidMainMenu::Move(const int32 Delta)
{
	Index = SolidMainMenu::WrapIndex(Index, Delta);
	RefreshRows();
}

bool FSolidMainMenu::TakeChosenRow()
{
	const bool bChosen = bRowChosen;
	bRowChosen = false;
	return bChosen;
}

void FSolidMainMenu::SetIndex(const int32 NewIndex)
{
	const int32 Count = SolidMainMenu::EntryCount();
	if (Count <= 0)
	{
		Index = 0;
		return;
	}
	Index = FMath::Clamp(NewIndex, 0, Count - 1);
	RefreshRows();
}

void FSolidMainMenu::SetAvailability(const int32 NewMaxSquadSize, const USolidGameState* NewState)
{
	bAvailabilitySet = true;
	MaxSquadSize = NewMaxSquadSize;
	State = NewState;
	RefreshRows();
}

bool FSolidMainMenu::ChooseCurrent()
{
	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(Index, Entry))
	{
		return false;
	}
	if (bAvailabilitySet && !SolidMainMenu::CanOpen(Entry, MaxSquadSize, State))
	{
		return false;
	}
	bRowChosen = true;
	return true;
}
