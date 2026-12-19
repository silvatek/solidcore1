#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Menus/SolidCredits.h"
#include "UI/SolidUiHost.h"
#include "Menus/SolidCharacterEditor.h"
#include "Menus/SolidConfirmation.h"
#include "Menus/SolidMainMenu.h"
#include "Menus/SolidMenuPointer.h"
#include "Menus/SolidMessagePopup.h"
#include "Menus/SolidCompanySelect.h"
#include "Menus/SolidPortal.h"
#include "Inventory/SolidInventory.h"
#include "Journal/SolidJournal.h"
#include "Company/SolidSquadBuilder.h"
#include "GameFramework/HUD.h"
#include "SolidStronghold.h"
#include "Strongholds/SolidNameSigns.h"
#include "SolidHUD.generated.h"

UCLASS()
class SOLIDCORE1_API ASolidHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Debug-panel lines from the frame just drawn, without the key hints. Filled when that panel is hidden. */
	const TArray<FString>& GetDebugPanelLines() const { return DebugPanelLines; }

	/** White "Playshot captured" at the top of the screen for 1.5 seconds. */
	void NotePlayshotCaptured();

	bool IsCreditsVisible() const { return Credits.IsOpen(); }
	void SetCreditsVisible(bool bVisible);

	bool IsJournalVisible() const { return Journal.IsOpen(); }
	void SetJournalVisible(bool bVisible);

	/** # shows the worn boxes and the pack. # again, Esc, or F10 closes it. */
	void ToggleInventory();
	/** Opens the inventory on that storage container. Zero is the first. */
	void OpenInventoryOn(int32 Index);
	bool IsInventoryVisible() const { return Inventory.IsOpen(); }

	/** Press a slot that holds an item, or the Craft button. Release on another slot, or on the button. */
	void PressInventory(float X, float Y);
	void ReleaseInventory(float X, float Y);
	void CancelInventoryDrag();

	/**
	 * Page Up and Page Down while the inventory is open.
	 * One container stays. A step that lands on another container cancels a held drag.
	 */
	void CycleInventoryContainer(int32 Delta);

	/** Company, squad boxes, and battle-plan keys. Drag a name onto a box. */
	void OpenSquadBuilder();
	bool IsSquadBuilderOpen() const { return SquadBuilder.IsOpen(); }
	void PressSquadBuilder(float X, float Y);
	void ReleaseSquadBuilder(float X, float Y);
	void CancelSquadDrag();
	/** Wheel over Company, the squad column, or Plans. A key does not scroll. */
	void ScrollSquadBuilder(float X, float Y, float Wheel);
	/** Esc, F10, and every other close forget the filters and the drag. */
	void ForgetSquadBuilderPage();
	/** Keeps the boxes and the keys, refreshes who walks with the captain, and closes the page. */
	void ConfirmSquadBuilder();

	/** Town list opened from Use portal. */
	void OpenPortal();
	void ClosePortal();
	bool IsPortalOpen() const { return Portal.IsOpen(); }
	int32 GetPortalIndex() const { return Portal.GetIndex(); }
	void MovePortalSelection(int32 Delta);
	void SetPortalIndex(int32 Index);

	/** Exit Game asks before it closes. OK is the first button. */
	void OpenExitConfirm();
	bool IsExitConfirmOpen() const { return ExitConfirm.IsOpen(); }
	int32 GetExitConfirmIndex() const { return static_cast<int32>(ExitConfirm.GetButton()); }
	void MoveExitConfirm(int32 Delta);
	void SetExitConfirmIndex(int32 Index);
	/** Closes the page. True when the highlighted button is OK. */
	bool AcceptExitConfirm();

	/** A stronghold site asked for a size and a type. Esc closes it and leaves the site. */
	void OpenStrongholdChoice(FIntPoint Cell, const TArray<FSolidStrongholdChoice>& Choices);
	void CloseStrongholdChoice();
	bool IsStrongholdChoiceOpen() const { return StrongholdSite.IsOpen(); }
	void MoveStrongholdChoice(int32 Delta);
	void MoveStrongholdChoiceGroup(int32 Delta);
	void SelectStrongholdChoiceNumber(int32 Ordinal);
	void SetStrongholdChoiceIndex(int32 Index);
	void SelectStrongholdChoiceButton(int32 Button);
	int32 GetStrongholdChoiceIndex() const { return StrongholdSite.GetIndex(); }
	int32 GetStrongholdChoiceCount() const { return StrongholdSite.GetCount(); }
	FIntPoint GetStrongholdChoiceCell() const { return StrongholdSite.GetCell(); }
	ESolidStrongholdSize GetStrongholdChoiceSize() const;
	ESolidStrongholdType GetStrongholdChoiceType() const;
	bool IsStrongholdConfirmRow() const;
	bool IsStrongholdCancelRow() const;
	ESolidStrongholdChoiceKind GetStrongholdChoiceKind() const;

	/**
	 * The oak page for the company stronghold's name.
	 * The title is the name when the page opened. Letters, digits, space, and Backspace edit the draft.
	 */
	void OpenStrongholdName(const FString& Current);
	void DismissStrongholdName();
	bool IsStrongholdNameOpen() const { return StrongholdName.IsOpen(); }
	const FString& GetStrongholdNameTitle() const { return StrongholdName.GetTitle(); }
	const FString& GetStrongholdNameDraft() const { return StrongholdName.GetDraft(); }
	/** 0 Confirm, 1 Cancel, or INDEX_NONE when the point misses both. */
	int32 StrongholdNameButtonAt(float X, float Y) const;
	/**
	 * Trim the draft and close the page.
	 * OutKept is the name to write when this returns true. An empty trim is not a name.
	 */
	bool AcceptStrongholdName(FString& OutKept);
	/** One edit key. Shift and caps choose a letter's case. Digits ignore that. */
	void TypeStrongholdName(const FKey& Key, bool bUpper);

	/** F12. The tech readout in the corner. Battle plans stay up either way. */
	void ToggleDebugPanel();

	/** One companion on a plain stage. Page Up and Page Down cycle the company. F10 returns to the world. */
	void OpenCharacterEditor();
	void CloseCharacterEditor();
	bool IsCharacterEditorOpen() const { return CharacterEditor.IsOpen(); }
	int32 GetCharacterEditorIndex() const { return CharacterEditorIndex; }
	void MoveCharacterEditor(int32 Delta);

	/** Up and Down wrap height, build, and gender. */
	void MoveCharacterEditorSlider(int32 Delta);
	int32 GetCharacterEditorSlider() const { return CharacterEditorSlider; }

	/**
	 * A press on a slider label selects it. A press on its track also starts a drag and writes OutFraction.
	 * Returns false when the point misses every slider.
	 */
	bool PressCharacterEditorSlider(float X, float Y, int32& OutSlider, bool& bBar, float& OutFraction);
	/** Continue a track drag from the horizontal position, including after the pointer leaves the row. */
	bool DragCharacterEditorSlider(float X, int32& OutSlider, float& OutFraction);
	void EndCharacterEditorSliderDrag();
	bool IsCharacterEditorSliderDragging() const { return bCharacterEditorSliderDrag; }

	/** Space. The stage draws the Viking skeleton as lines instead of the skinned body. */
	void SetCharacterEditorSkeleton(bool bShow);
	bool IsCharacterEditorSkeleton() const { return bCharacterEditorSkeleton; }

	/** Name of the bone under the pointer. Empty hides the tip. */
	void SetSkeletonBoneTip(const FString& Tip);
	const FString& GetSkeletonBoneTip() const { return SkeletonBoneTip; }

	/** The startup page. A company row is a pick. OK, New company, and Quit are the buttons. */
	bool IsCompanyChoiceOpen() const;
	int32 CompanyChoiceCount() const;
	int32 GetCompanyChoiceIndex() const { return CompanySelect.GetIndex(); }
	void MoveCompanyChoice(int32 Delta);
	void MoveCompanyChoiceGroup(int32 Delta);
	void SetCompanyChoiceIndex(int32 Index);
	void SelectCompanyChoiceNumber(int32 Ordinal);
	void ConfirmCompanyChoice();

	/** F10. Closes an open page, including the name page and the character editor, or toggles the main menu. */
	void HandleMenuKey();
	/** Esc. Closes the menu, the exit confirmation, the portal, the squad builder, the journal, the inventory, the credits page, the character editor, a stronghold choice, and the name page. */
	void CloseMenuOverlay();
	/** Hide the menu list. Leaves the credits page as it is. */
	void CloseMainMenu();
	bool IsMainMenuOpen() const { return MainMenu.IsOpen(); }
	int32 GetMainMenuIndex() const { return MainMenu.GetIndex(); }
	void MoveMainMenuSelection(int32 Delta);
	void SetMainMenuIndex(int32 Index);

	/** Rows from the choice list drawn this frame. Empty for the journal and credits. */
	void SetChoicePointerRows(const TArray<SolidMenuPointer::FRow>& Rows);
	/**
	 * When the main menu or the portal list is open and the point hits a row, select it.
	 * A miss leaves the keyboard selection alone.
	 */
	bool SelectChoiceAt(float X, float Y);

	/** The furnishing column row under this point. INDEX_NONE when the column is closed or the point misses. */
	int32 FurnishingRowAt(float X, float Y) const;

	/** Empty clears the label. Shown beside the pointer while it rests on the cave opening. */
	void SetCavePassageTip(const FString& Tip);
	const FString& GetCavePassageTip() const { return CavePassageTip; }

	/** Catalog name of a pile within reach, or empty. A passage tip wins when both are set. */
	void SetForageTip(const FString& Tip);
	const FString& GetForageTip() const { return ForageTip; }

	/** An event message. A click, Enter, Esc, or F10 closes it. */
	void ShowMessage(const TCHAR* MessageId, const TCHAR* Text);
	bool IsMessageVisible() const { return MessagePopup.IsOpen(); }
	const FString& GetMessageText() const { return MessagePopup.GetText(); }
	const FString& GetMessageId() const { return MessagePopup.GetId(); }
	void CloseMessage();

protected:
	void EnsureSightIndicator();
	void RemoveSightIndicator();
	void DrawJournalPopup() const;
	void DrawInventoryPopup();
	void DrawMessagePopup() const;
	void DrawCharacterEditorPanel();
	void DrawCompanyChoice();
	void DrawMainMenuPopup();
	void DrawPortalPopup();
	void DrawExitConfirm();
	void DrawStrongholdChoice();
	void DrawStrongholdName();
	void DrawSquadBuilderPopup();
	void DrawPlayshotNote() const;
	/** Wall-clock time when the playshot note leaves the screen. */
	double PlayshotNoteUntilSeconds = 0.0;
	/** Wall-clock timestamps (seconds) for frames in the rolling FPS window. */
	TArray<double> RecentFrameTimes;
	/** Debug-panel lines from the frame just drawn, without the key hints. A playshot stamps these into the PNG. */
	TArray<FString> DebugPanelLines;

	/** Rolling average window for the FPS gauge. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float FpsAverageWindowSeconds = 2.f;

	/** Interactive panels. The host puts the open panel on screen. */
	FSolidUiHost UiHost;

	/** Credits panel, opened from the main menu. */
	FSolidCredits Credits;

	/** Journal page, opened from the main menu. Lists events that have fired. */
	FSolidJournal Journal;

	/** Inventory page. Worn boxes and the captain's pack. */
	FSolidInventory Inventory;

	/** Squad builder, opened from the main menu once two companions are allowed. */
	FSolidSquadBuilder SquadBuilder;

	bool bSquadPageReady = false;
	SolidSquadBuilder::FPage SquadPage;
	float SquadOriginX = 0.f;
	float SquadOriginY = 0.f;

	/** Select-company page. The page owns the pick and the buttons. */
	FSolidCompanySelect CompanySelect;

	/** F10 main menu. The menu owns whether it is open and which row is highlighted. */
	FSolidMainMenu MainMenu;

	/** Town list from Use portal. The portal owns whether it is open and which place is highlighted. */
	FSolidPortal Portal;

	/** Exit Game. The confirmation owns the message and the OK and Cancel buttons. */
	FSolidConfirmation ExitConfirm;

	/** Event message. The page owns whether it is open, the id, and the line. */
	FSolidMessagePopup MessagePopup;

	/** The company stronghold's name. Enter keeps the draft. Esc and F10 leave the previous name. */
	FSolidStrongholdName StrongholdName;

	/** Size rows, type rows, Confirm, and Cancel. Confirm commits the picked size and type. */
	FSolidStrongholdSite StrongholdSite;

	bool IsStrongholdRowEnabled(const FSolidStrongholdChoice& Choice) const;

	/** Tech readout (build, FPS, pawn, terrain). On until F12. */
	UPROPERTY(VisibleAnywhere, Category = "HUD")
	bool bShowDebugPanel = true;

	/** Full-screen companion stage from the main menu. */
	FSolidCharacterEditor CharacterEditor;

	/** Company roster index while the character editor is open. */
	UPROPERTY(VisibleAnywhere, Category = "HUD")
	int32 CharacterEditorIndex = 0;

	/** Selected height, build, or gender slider. */
	UPROPERTY(VisibleAnywhere, Category = "HUD")
	int32 CharacterEditorSlider = 0;

	/** Tracks drawn last frame. A click uses these. */
	TArray<FSolidSliderRow> CharacterEditorSliderRows;

	/** The track the pointer grabbed. */
	bool bCharacterEditorSliderDrag = false;
	int32 CharacterEditorSliderDragIndex = INDEX_NONE;

	/** Space is showing bone lines. Closing the editor returns to the body. */
	bool bCharacterEditorSkeleton = false;

	/** Hover name drawn beside the pointer while the skeleton is showing. */
	FString SkeletonBoneTip;

	/** Top-right eye / eagle widget has been added to the viewport. */
	bool bSightIndicatorAdded = false;

	/** Stronghold name and "Click to enter", "Leave stronghold", a lair line, or empty when the pointer is elsewhere. */
	FString CavePassageTip;

	/** Stick or Pitch, or empty when the pointer is not over a pile within reach. */
	FString ForageTip;

	/** Inventory boxes drawn last frame, in content pixels, plus where that page sits. */
	bool bInventoryHitReady = false;
	bool bInventoryChestOpen = false;
	/** Previous and next on the chest heading. Hidden when one container is open. */
	SolidInventory::FHeadingMarks InventoryMarks;
	SolidInventory::FPage InventoryPage;
	float InventoryOriginX = 0.f;
	float InventoryOriginY = 0.f;

	/** Furnishing column rows drawn last frame, as X, Y, width, height. */
	TArray<FVector4> FurnishingRowRects;
};
