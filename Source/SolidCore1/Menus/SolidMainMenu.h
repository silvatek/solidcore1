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
	AutoPlaythrough,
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
	StartAutoPlaythrough,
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

/** The F10 main menu. It owns which row is highlighted, and the widget the host shows. */
class FSolidMainMenu : public FSolidUiPanel
{
public:
	int32 GetIndex() const;

	void Toggle();
	void Move(int32 Delta);
	void SetIndex(int32 Index);
	/** True once after a row is clicked. The next ask clears it. */
	bool TakeChosenRow();
	/** Selects the row under this absolute point. */
	bool SelectAt(float X, float Y);
	/** Chooses the current row when that row can open. */
	bool ChooseCurrent();
	/** Rows that cannot open draw the disabled look. */
	void SetAvailability(int32 MaxSquadSize, const USolidGameState* State);

protected:
	virtual void BuildWidget() override;

private:
	void RefreshRows();

	int32 Index = 0;
	bool bRowChosen = false;
	bool bAvailabilitySet = false;
	int32 MaxSquadSize = 0;
	const USolidGameState* State = nullptr;
	TSharedPtr<SVerticalBox> Rows;
	TArray<TSharedPtr<SWidget>> RowWidgets;
};
