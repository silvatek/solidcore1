#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UI/SolidUiPanel.h"

/** Entries shown by the F10 main menu. Order is the on-screen order. */
enum class ESolidMainMenuItem : uint8
{
	UsePortal,
	Journal,
	BuildSquad,
	CharacterEditor,
	AutoPlay,
	DebugShot,
	Credits,
	ExitGame,
};

/** What confirming a menu entry does. The pawn performs play actions. The UI manager performs UI actions. */
enum class ESolidMainMenuAction : uint8
{
	None,
	OpenPortal,
	ShowJournal,
	ShowCredits,
	OpenSquad,
	OpenCharacterEditor,
	StartAutoPlay,
	TakeDebugShot,
	Quit,
};

struct FSolidMainMenuEntry
{
	ESolidMainMenuItem Item = ESolidMainMenuItem::UsePortal;
	FString Label;
};

class USolidGameState;

namespace SolidMainMenu
{
	/** Menu on Xbox, Options on PlayStation. The same key as F10. */
	inline FKey ControllerKey()
	{
		return EKeys::Gamepad_Special_Right;
	}

	void CollectEntries(TArray<FSolidMainMenuEntry>& OutEntries);
	int32 EntryCount();
	bool FindEntry(int32 Index, FSolidMainMenuEntry& OutEntry);
	ESolidMainMenuAction ActionForItem(ESolidMainMenuItem Item);

	/** Move Index by Delta and wrap inside the entry list. */
	int32 WrapIndex(int32 Index, int32 Delta);

	/** False when this row cannot open yet. */
	bool CanOpen(const FSolidMainMenuEntry& Entry, int32 MaxSquadSize, const USolidGameState* State);
}

/** The F10 main menu. Numbered lines, the highlight, and the choice come from the UI panel. */
class FSolidMainMenu : public FSolidUiPanel
{
public:
	void Toggle();
	/** Rows that cannot open draw the disabled look. */
	void SetAvailability(int32 MaxSquadSize, const USolidGameState* State);
	virtual void SelectNumberedOption(int32 Index) override;
	/** The chosen row asks the manager to hide the menu and perform that row's follow-up. */
	virtual FSolidPanelResult Confirm(UWorld* LiveWorld) override;
	virtual bool HandlesOverlayClick() const override;
	virtual bool ConfirmAfterSelect() override;

protected:
	virtual void BuildWidget() override;
	virtual int32 GetRowCount() const override;
	virtual FString GetRowLabel(int32 Row) const override;
	virtual bool CanOpenRow(int32 Row) const override;

private:
	bool bAvailabilitySet = false;
	int32 MaxSquadSize = 0;
	const USolidGameState* State = nullptr;
};
