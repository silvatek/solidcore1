#pragma once

#include "CoreMinimal.h"
#include "CharacterEditor/SolidCharacterEditor.h"
#include "Menus/SolidCompanySelect.h"
#include "Menus/SolidConfirmation.h"
#include "Menus/SolidCredits.h"
#include "Menus/SolidFurnishingColumn.h"
#include "Menus/SolidMainMenu.h"
#include "Company/SolidSquadBuilder.h"
#include "Inventory/SolidInventory.h"
#include "Strongholds/SolidNameSigns.h"
#include "Strongholds/SolidStronghold.h"
#include "Journal/SolidJournal.h"
#include "Menus/SolidMessagePopup.h"
#include "Menus/SolidPortal.h"
#include "UI/SolidUiPanel.h"
#include "Widgets/SWidget.h"
#include "SolidUiManager.generated.h"

class FSolidUiPanel;
class UWorld;
class UInputComponent;
class APlayerController;

/** A follow-up the UI Manager can perform after a panel confirms. */
enum class ESolidUiAction : uint8
{
	None,
	OpenPortal,
	ShowJournal,
	ShowCredits,
	OpenSquad,
	StartAutoPlay,
	TakeDebugShot,
	ShowConfirmation,
	Quit,
	ShowInventory,
	ShowSquad,
	ShowStrongholdSite,
	ShowMessagePopup,
	ShowCompanySelect,
	ShowFurnishing,
	ShowStrongholdName,
	ShowMainMenu,
	ShowCharacterEditor,
};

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
UCLASS()
class SOLIDCORE1_API USolidUiManager : public UObject
{
	GENERATED_BODY()

public:
	USolidUiManager();
	~USolidUiManager();

	/** True when the panel on screen is an overlay. */
	bool IsOverlaid() const;
	/** True when the panel on screen hides the HUD chips and the battle board. */
	bool HidesHud() const;
	/** True when the panel on screen freezes camera movement. */
	bool FreezesCamera() const;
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
	FSolidSquadBuilder& GetSquadBuilder();
	const FSolidSquadBuilder& GetSquadBuilder() const;
	FSolidStrongholdName& GetStrongholdName();
	const FSolidStrongholdName& GetStrongholdName() const;
	FSolidStrongholdSite& GetStrongholdSite();
	const FSolidStrongholdSite& GetStrongholdSite() const;
	FSolidCharacterEditor& GetCharacterEditor();
	const FSolidCharacterEditor& GetCharacterEditor() const;

	/** Binds UI keys on this manager. F10 opens the main menu. Escape closes it. Slash and View open inventory. */
	void BindInput(UWorld* LiveWorld);
	/**
	 * Alt-P, and a debug shot. One picture of the Play In Editor view, in Saved/Playshots.
	 * Playshot sits on the UI Manager until a better home is chosen.
	 */
	void TakePlayshot();
	/**
	 * Ctrl-Shift-M. The next quad split, and the loaded ground rebuilds.
	 * Quad-split sits on the UI Manager until a better home is chosen.
	 */
	void CycleQuadSplit();
	/** F10. Opens the main menu when no overlay is up. */
	void ToggleMainMenu();
	/** Escape. Closes the open overlay, or leaves arrange when no overlay is up. */
	void CloseFromInput();
	/** Opens or closes the inventory. */
	void ToggleInventory();
	/** Backslash. Starts or leaves arrange furniture. */
	void ToggleArrange();
	/** Q or E. Turns a held arrange piece. */
	void TurnArrange(int32 Steps);
	/** Confirms the open overlay, or the main menu when no overlay is up. */
	void Confirm();
	/** Chooses the numbered row or button on the open panel. */
	void ChooseNumber(int32 Index);
	/** Performs an action the manager can take, such as showing a panel or quitting. */
	void PerformUiAction(ESolidUiAction Action);
	/** Puts the open panel's current widget on screen. */
	void RefreshShownWidget();
	void Hide();
	/** Close is the panel's own button. A hit takes the panel down. */
	bool CloseAt(float X, float Y);
	/** Selects the open panel under this point. */
	bool SelectAt(float X, float Y);
	/** Selects the option on the open panel whose label is Text. */
	bool SelectOptionWithText(const FString& Text);
	/** Moves the highlight on the open overlay. True when that overlay took the move. */
	bool Move(int32 Delta);
	/** Moves between groups on the open overlay. True when that overlay took the move. */
	bool MoveGroup(int32 Delta);

	void ToggleMainMenuFromInput();
	void CloseFromKey();
	void ToggleInventoryFromInput();
	void ToggleInventoryFromController();
	void ToggleArrangeFromInput();
	void TurnArrangeClockwiseFromInput();
	void TurnArrangeAnticlockwiseFromInput();
	void MoveUpFromInput();
	void MoveDownFromInput();
	void MoveLeftFromInput();
	void MoveRightFromInput();
	void PreviousFromInput();
	void NextFromInput();
	void PreviousContainerFromInput();
	void NextContainerFromInput();
	void ConfirmFromInput();
	/** Offers the key to the open panel. */
	void HandleKeyFromInput(FKey Key);
	void PollPointer();
	void PollOverlayClick();
	/** A click on the name sign, the arrange plate, or the arrange floor. */
	void HandleWorldUiClick();
	void PollInventoryPointer();
	void PollSquadBuilderPointer();
	/**
	 * The main menu, the exit confirmation, and the portal follow the pointer.
	 * The site page keeps its pick until a click.
	 */
	static bool MenuSelectsOnHover(
		bool bMainMenu,
		bool bExitConfirm,
		bool bPortal,
		bool bStrongholdChoice);
	void PollMenuPointerHover();
	void ChooseNumberFromKey(FKey Key);
	/** A letter, digit, space, or Backspace while the name page is open. */
	void NameSignKey(FKey Key);
	void UnbindInput();
	/** Reads the mouse point and the absolute point. When bRay is true, also fills the world ray. False when there is no mouse point. */
	bool QueryMouse(FSolidMouseInfo& Mouse, bool bRay) const;

private:
	void Show(UWorld* LiveWorld, FSolidUiPanel& ShownPanel);
	/** Close hides this panel. A numbered choice confirms it. */
	void SetHandlers(FSolidUiPanel& UiPanel);
	/** Every panel this manager owns. */
	TArray<FSolidUiPanel*> AllUiPanels();
	/** Opens the first panel that says this world click launches it. */
	bool LaunchPanelFromClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld);
	/** Keeps the open journal, company choice, squad builder, inventory, and furnishing column current. */
	void RefreshOpenPanels();
	void MoveFromInput(int32 Delta);
	void MoveGroupFromInput(int32 Delta);
	/** True when the open panel handled the key. */
	bool HandleKey(FKey Key);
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
	TUniquePtr<FSolidSquadBuilder> SquadBuilder;
	TUniquePtr<FSolidStrongholdName> StrongholdName;
	TUniquePtr<FSolidStrongholdSite> StrongholdSite;
	TUniquePtr<FSolidCharacterEditor> CharacterEditor;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UInputComponent> Input;
	TWeakObjectPtr<APlayerController> InputOwner;
	FTimerHandle PointerTimer;
	bool bOverlayPointerWasDown = false;
	bool bSquadPointerWasDown = false;
	/** Last pointer sample while a choice list was open. A still pointer does not fight the keys. */
	bool bMenuPointerSampled = false;
	FVector2D MenuPointerSample = FVector2D::ZeroVector;
	int32 MenuPointerPage = 0;
	/** The name page hears a key once per frame. Shift and the plain chord can both match. */
	FKey NameSignKeySeen;
	uint64 NameSignKeyFrame = 0;
	FSolidUiPanel* Panel = nullptr;
	TSharedPtr<SWidget> Widget;
	TSharedPtr<SWidget> Pointer;
};
