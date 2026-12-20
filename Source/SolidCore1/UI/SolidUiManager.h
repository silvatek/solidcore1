#pragma once

#include "CoreMinimal.h"
#include "Menus/SolidCompanySelect.h"
#include "Menus/SolidConfirmation.h"
#include "Menus/SolidCredits.h"
#include "Menus/SolidFurnishingColumn.h"
#include "Menus/SolidMainMenu.h"
#include "Inventory/SolidInventory.h"
#include "Journal/SolidJournal.h"
#include "Menus/SolidMessagePopup.h"
#include "Menus/SolidPortal.h"
#include "Widgets/SWidget.h"

class FSolidUiPanel;
class UWorld;

/**
 * The manager for the game's interactive panels.
 * It owns the panels, puts the open panel on screen, keeps that panel there
 * while the player uses it, and takes the panel down when the panel closes.
 * The manager is the UI the player is looking at. A closed manager shows no panel.
 *
 * One manager owns that screen life for every panel. The game shows one interactive
 * panel at a time, so one place decides which panel is up and when it leaves.
 * A panel then stays the panel: its own state, its own look, and its own answers.
 * If each panel put itself on screen and took itself down, every panel would also
 * own the shared job of opening, covering, and closing the UI.
 */
class FSolidUiManager
{
public:
	FSolidUiManager();
	~FSolidUiManager();

	/** True when the panel on screen is an overlay. */
	bool IsOverlaid() const;
	FSolidUiPanel* GetPanel() const;
	FSolidCredits& GetCredits();
	const FSolidCredits& GetCredits() const;
	FSolidMainMenu& GetMainMenu();
	const FSolidMainMenu& GetMainMenu() const;
	FSolidConfirmation& GetConfirmation();
	const FSolidConfirmation& GetConfirmation() const;
	FSolidPortal& GetPortal();
	const FSolidPortal& GetPortal() const;
	FSolidFurnishingColumn& GetFurnishingColumn();
	const FSolidFurnishingColumn& GetFurnishingColumn() const;
	FSolidMessagePopup& GetMessagePopup();
	const FSolidMessagePopup& GetMessagePopup() const;
	FSolidJournal& GetJournal();
	const FSolidJournal& GetJournal() const;
	FSolidCompanySelect& GetCompanySelect();
	const FSolidCompanySelect& GetCompanySelect() const;
	FSolidInventory& GetInventory();
	const FSolidInventory& GetInventory() const;

	void ShowCredits(UWorld* LiveWorld);
	void ShowMainMenu(UWorld* LiveWorld);
	void ShowConfirmation(UWorld* LiveWorld, const FString& Message);
	void ShowPortal(UWorld* LiveWorld);
	void ShowFurnishingColumn(UWorld* LiveWorld, int32 Highlight);
	void ShowMessage(UWorld* LiveWorld, const TCHAR* MessageId, const TCHAR* Text);
	void ShowJournal(UWorld* LiveWorld);
	void ShowCompanyChoice(UWorld* LiveWorld);
	void Show(UWorld* LiveWorld, FSolidUiPanel& ShownPanel);
	/** Rebuilds the open company choice when the proxy list arrives. */
	void RefreshCompanyChoice(UWorld* LiveWorld);
	/** Shows, refreshes, or hides company choice from the game instance. */
	void UpdateCompanyChoice(UWorld* LiveWorld);
	/** Confirms the focused company button. True when that confirm ran. */
	bool ConfirmCompanyChoice();
	/** A click on the open company choice. A button hit confirms. */
	bool ClickCompanyChoice(float X, float Y);
	/** Rebuilds the open journal from the current lines. The proxy answer can arrive after the page opens. */
	void RefreshJournal(UWorld* LiveWorld);
	void Hide();
	/** True when the action belongs to the UI, such as showing credits. */
	bool TakeMenuAction(UWorld* LiveWorld, ESolidMainMenuAction Action);
	/** Close is the panel's own button. A hit takes the panel down. */
	bool CloseAt(float X, float Y);
	/** Selects the main menu row under this point. */
	bool SelectMainMenuAt(float X, float Y);
	/** Selects the confirmation button under this point. */
	bool SelectConfirmationAt(float X, float Y);
	/** Selects the portal row under this point. */
	bool SelectPortalAt(float X, float Y);
	/** Selects the furnishing row under this point. */
	bool SelectFurnishingAt(float X, float Y);
	/** Selects the company row or button under this point. True when the hit is a button. */
	bool SelectCompanyAt(float X, float Y);
	/** Selects the option on the open panel whose label is Text. */
	bool SelectOptionWithText(const FString& Text);
	/** Moves the highlight on the open overlay. True when that overlay took the move. */
	bool Move(int32 Delta);
	/** Moves between groups on the open overlay. True when that overlay took the move. */
	bool MoveGroup(int32 Delta);

private:
	void ReplaceShownWidget(UWorld* LiveWorld, const TSharedPtr<SWidget>& OldWidget);

	TUniquePtr<FSolidCredits> Credits;
	TUniquePtr<FSolidMainMenu> MainMenu;
	TUniquePtr<FSolidConfirmation> Confirmation;
	TUniquePtr<FSolidPortal> Portal;
	TUniquePtr<FSolidFurnishingColumn> FurnishingColumn;
	TUniquePtr<FSolidMessagePopup> MessagePopup;
	TUniquePtr<FSolidJournal> Journal;
	TUniquePtr<FSolidCompanySelect> CompanySelect;
	TUniquePtr<FSolidInventory> Inventory;
	TWeakObjectPtr<UWorld> World;
	FSolidUiPanel* Panel = nullptr;
	TSharedPtr<SWidget> Widget;
	TSharedPtr<SWidget> Pointer;
};
