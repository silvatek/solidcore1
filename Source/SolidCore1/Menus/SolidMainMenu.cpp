#include "SolidMainMenu.h"
#include "UI/SolidUiManager.h"
#include "Company/SolidSquadBuilder.h"
#include "Engine/World.h"
#include "SolidGameMode.h"
#include "Game/SolidGameState.h"
#include "Autoplay/SolidAutoPlay.h"

void SolidMainMenu::CollectEntries(TArray<FSolidMainMenuEntry>& OutEntries)
{
	OutEntries.Reset();
	OutEntries.Add({ ESolidMainMenuItem::UsePortal, TEXT("Use portal") });
	OutEntries.Add({ ESolidMainMenuItem::Journal, TEXT("Journal") });
	OutEntries.Add({ ESolidMainMenuItem::BuildSquad, TEXT("Build squad") });
	OutEntries.Add({ ESolidMainMenuItem::CharacterEditor, TEXT("Character editor") });
	for (int32 Index = 0; Index < FSolidAutoPlay::ScriptsCount; ++Index)
	{
		const FSolidAutoPlay::FScript& Script = FSolidAutoPlay::Scripts[Index];
		if (!Script.bOnMenu || !Script.Name)
		{
			continue;
		}
		OutEntries.Add({ ESolidMainMenuItem::AutoPlay, Script.Name });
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
	case ESolidMainMenuItem::AutoPlay:
		return ESolidMainMenuAction::StartAutoPlay;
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
	if (Entry.Item == ESolidMainMenuItem::AutoPlay)
	{
		if (!State)
		{
			return true;
		}
		for (int32 ScriptIndex = 0; ScriptIndex < FSolidAutoPlay::ScriptsCount; ++ScriptIndex)
		{
			const FSolidAutoPlay::FScript& Script = FSolidAutoPlay::Scripts[ScriptIndex];
			if (Script.Name && Entry.Label == Script.Name)
			{
				return FSolidAutoPlay::CanStart(*State, ScriptIndex);
			}
		}
		return false;
	}
	return true;
}

void FSolidMainMenu::SelectNumberedOption(const int32 Index)
{
	if (Index < 0 || Index >= SolidMainMenu::EntryCount())
	{
		return;
	}
	SetIndex(Index);
	RequestNumber();
}

void FSolidMainMenu::Toggle()
{
	if (IsOpen())
	{
		Close();
		return;
	}
	Open();
	SetIndex(0);
}

void FSolidMainMenu::BuildWidget()
{
	BuildTitledList(TEXT("Main Menu"));
}

int32 FSolidMainMenu::GetRowCount() const
{
	return SolidMainMenu::EntryCount();
}

FString FSolidMainMenu::GetRowLabel(const int32 Row) const
{
	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(Row, Entry))
	{
		return FString();
	}
	return Entry.Label;
}

bool FSolidMainMenu::CanOpenRow(const int32 Row) const
{
	if (!bAvailabilitySet)
	{
		return true;
	}
	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(Row, Entry))
	{
		return false;
	}
	return SolidMainMenu::CanOpen(Entry, MaxSquadSize, State);
}

void FSolidMainMenu::SetAvailability(const int32 NewMaxSquadSize, const USolidGameState* NewState)
{
	bAvailabilitySet = true;
	MaxSquadSize = NewMaxSquadSize;
	State = NewState;
	RefreshRows();
}

bool FSolidMainMenu::HandlesOverlayClick() const
{
	return true;
}

bool FSolidMainMenu::ConfirmAfterSelect()
{
	return ChooseCurrent() && TakeChosenRow();
}

FSolidPanelResult FSolidMainMenu::Confirm(UWorld* LiveWorld)
{
	FSolidPanelResult Result;
	if (!IsOpen())
	{
		return Result;
	}
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return Result;
	}

	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(GetIndex(), Entry))
	{
		return Result;
	}
	if (!CanOpenRow(GetIndex()))
	{
		return Result;
	}
	if (SolidMainMenu::ActionForItem(Entry.Item) == ESolidMainMenuAction::OpenSquad
		&& !SolidSquadBuilder::CanOpen(GameMode->GetMaxSquadSize()))
	{
		return Result;
	}
	if (Entry.Item == ESolidMainMenuItem::AutoPlay)
	{
		const USolidGameState* LiveState = GameMode->GetConfiguration();
		if (LiveState && !FSolidAutoPlay::CanStart(*LiveState))
		{
			return Result;
		}
	}

	Result.bHideSelf = true;
	switch (SolidMainMenu::ActionForItem(Entry.Item))
	{
	case ESolidMainMenuAction::OpenPortal:
		Result.Action = ESolidUiAction::OpenPortal;
		break;
	case ESolidMainMenuAction::ShowJournal:
		Result.Action = ESolidUiAction::ShowJournal;
		break;
	case ESolidMainMenuAction::ShowCredits:
		Result.Action = ESolidUiAction::ShowCredits;
		break;
	case ESolidMainMenuAction::OpenSquad:
		Result.Action = ESolidUiAction::OpenSquad;
		break;
	case ESolidMainMenuAction::OpenCharacterEditor:
		Result.Action = ESolidUiAction::ShowCharacterEditor;
		break;
	case ESolidMainMenuAction::StartAutoPlay:
		Result.Action = ESolidUiAction::StartAutoPlay;
		break;
	case ESolidMainMenuAction::TakeDebugShot:
		Result.Action = ESolidUiAction::TakeDebugShot;
		break;
	case ESolidMainMenuAction::Quit:
		Result.Action = ESolidUiAction::ShowConfirmation;
		break;
	default:
		break;
	}
	return Result;
}
