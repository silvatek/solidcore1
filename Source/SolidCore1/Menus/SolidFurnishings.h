#pragma once

#include "CoreMinimal.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "Strongholds/Furnishings/SolidStrongholdGrid.h"
#include "UI/SolidUiPanel.h"
#include "Widgets/Text/STextBlock.h"

class ASolidFurnishing;
class ASolidGameMode;
class ASolidStrongholdInterior;

/**
 * The furnishings panel. It lists the furniture catalogue while arrange is open.
 * The highlight and the choice come from the UI panel.
 * The panel lifts one piece on the captain's floor, turns it, and puts it down.
 */
class FSolidFurnishings : public FSolidUiPanel
{
public:
	inline static constexpr const TCHAR* CloseLabel = TEXT("Close");

	struct FContext
	{
		/** The company stronghold. The open world and the tunnels are not. */
		bool bInStronghold = false;
		/** A menu, the inventory, the journal, a message, or the squad builder. */
		bool bOverlay = false;
	};

	/** One facing. Six of these return a piece to the facing it started with. */
	static constexpr float FacingDeg = 60.f;

	/** Where a held piece is drawn, in the interior's local space. */
	struct FDraw
	{
		FVector Local = FVector::ZeroVector;
		float Yaw = 0.f;
		bool bGhost = false;
	};

	/** The floor plane under a pointer ray, in the interior's local space. */
	struct FTrace
	{
		bool bPlane = false;
		bool bCell = false;
		int32 X = 0;
		int32 Y = 0;
		FVector Point = FVector::ZeroVector;
	};

	enum class EConfirm : uint8
	{
		None,
		Lifted,
		Placed,
		Refused,
		Opened,
	};

	/** The panel sits beside arrange. Play continues while it is up. */
	virtual bool IsOverlay() const override;
	virtual void AfterShow(UWorld* LiveWorld) override;
	virtual void Close() override;
	virtual bool Refresh(UWorld* LiveWorld) override;
	/** True when the pointer ray hits an arrange sign. That click toggles arrange. */
	virtual bool IsLaunchClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld) override;
	/**
	 * While arranging, a world click updates the pointer, lifts the chosen catalog row,
	 * or confirms the placement. False when arrange is off.
	 */
	virtual bool HandleWorldClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld) override;
	/** Release while a piece is held. True when that release puts the piece down. */
	bool DropHeldFurnishing(const FSolidMouseInfo& Mouse, UWorld* LiveWorld);
	/** A click on a list row lifts a new piece of that kind. False when that kind is at its limit. */
	bool LiftFurnishingCatalog(int32 Row);
	/** Left click on the captain's floor. */
	void ConfirmArrangeFurniture();
	/** Up and Down. False when the column is closed. */
	bool MoveFurnishingBrowser(int32 Steps);
	/** Q and wheel up are positive. E and wheel down are negative. */
	void TurnArrangeFurniture(int32 Steps);
	/** One facing per wheel notch. Wheel up is positive, the same way as Q. */
	static int32 WheelSteps(float Axis);
	/** Esc while a piece is held. The mode stays on. False when nothing is held. */
	bool PutBackArrangeFurniture();
	/**
	 * The hex under the pointer, when the pointer is showing.
	 * bPointer is false while the right button looks, so nothing is highlighted.
	 */
	void UpdateArrangePointer(const FVector& Origin, const FVector& Direction, bool bPointer);
	/** Nothing selected, or the name of the held piece. */
	const FString& SelectedItemLabel() const { return SelectedItemText; }

	/** A piece is held on the arrange floor. */
	bool IsHoldingFurnishing() const { return IsHolding(); }
	/** Catalog name of the held piece. Empty when nothing is held. */
	const TCHAR* HeldFurnishingName() const;
	/** Facing of the held piece, in degrees. Zero when nothing is held. */
	float HeldFurnishingRotationDeg() const { return IsHolding() ? GhostUsed.RotationDeg : 0.f; }
	/** Catalogue row lit in the column. */
	int32 FurnishingBrowserHighlight() const { return CatalogHighlight(); }
	/** Catalog name beside the pointer. Empty when the hex is bare. */
	const TCHAR* ArrangeHoverName() const { return HoverName(); }

	/** The interior whose floor is being arranged. The world owns it. */
	ASolidStrongholdInterior* ArrangeInterior() const { return ArrangeRoom.Get(); }
	/** Drops the floor display. The interior keeps the pieces that were put down. */
	void ClearArrangeFloor();
	/** Marks the arrange sign done while arrange is on. */
	void RefreshArrangeSign();
	/**
	 * Matches the floor actors to the arrange pieces, then poses them and marks the hover hexes.
	 * A newly held catalogue piece is spawned. A put-back piece is destroyed.
	 */
	void ApplyArrangeActors();
	/** The furnishing mesh in front of the floor point, if the ray hits one. */
	bool FurnishingInFront(
		const FVector& Origin,
		const FVector& Direction,
		float FloorDistance,
		bool bHasFloor,
		int32& OutX,
		int32& OutY) const;

	bool IsOn() const { return bOn; }
	bool IsHolding() const { return Held != INDEX_NONE; }
	bool IsBrowserOpen() const { return bBrowser; }
	int32 BrowserColumn() const { return BrowserX; }
	int32 BrowserRow() const { return BrowserY; }
	/** Catalogue row lit in the column. The first row is 0. */
	int32 CatalogHighlight() const { return Highlight; }
	/** The pointer is on a piece that is already down. */
	bool HoverIsPlaced() const;

	/**
	 * A furnishing mesh closer than the floor point is the piece under the pointer.
	 * The floor hex behind that mesh is not.
	 */
	static bool FurnishingIsInFront(float MeshDistance, bool bHasFloor, float FloorDistance);
	int32 HeldIndex() const { return Held; }
	float FloorZ() const { return FloorHeight; }
	int32 PieceCount() const { return Pieces.Num(); }

	/**
	 * `\` or the sign.
	 * Turning on needs the stronghold and a clear screen.
	 * Turning off puts a held piece back.
	 * An overlay leaves the mode as it is.
	 */
	bool Toggle(const FContext& Context);

	/** Esc with nothing held, or leaving the stronghold. A held piece goes back first. */
	void Leave();

	/**
	 * The captain's floor for this visit.
	 * Cells already omit stairs, landings, and gaps.
	 * The entrance and the captain's cell are blocked when the flags say so.
	 */
	void Open(
		const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& InPieces,
		const TArray<SolidStrongholdGrid::FHex>& InCells,
		const SolidStrongholdGrid::FCell& InEntrance,
		bool bInHasEntrance,
		const SolidStrongholdGrid::FCell& InCaptain,
		bool bInHasCaptain,
		float InFloorZ,
		int32 InLevel = 0);

	void ClearHover();

	/** A cell on this floor. Any other cell clears the hover. */
	void SetHover(int32 X, int32 Y);

	/** Catalog name of the piece on the hover cell. Empty when the cell is bare. */
	const TCHAR* HoverName() const;

	/** Hexes the pointer marks. Empty when the pointer is off the floor. */
	void HighlightHexes(TArray<SolidStrongholdGrid::FHex>& Out) const;

	/**
	 * Left click.
	 * A piece lifts. A legal ghost cell puts it down. An illegal cell keeps it held.
	 * An empty cell that can hold a piece, while nothing is held, opens the browser there.
	 * A blocked cell leaves the browser as it is.
	 */
	EConfirm Confirm();

	/**
	 * Up and Down while the column is open. Steps wrap through the catalogue.
	 * A closed column does nothing.
	 */
	bool MoveCatalog(int32 Steps, int32 RowCount);

	/**
	 * A catalogue row, lifted onto the hex that opened the column.
	 * Counted is every piece the stronghold holds, on every floor.
	 * A row at its limit stays in the column and lifts nothing.
	 */
	EConfirm LiftCatalog(int32 Row, const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted);

	/**
	 * A catalogue row, lifted onto the hex under the pointer.
	 * The column does not have to be open, and no earlier hex click is required.
	 * Counted is every piece the stronghold holds, on every floor.
	 * A row at its limit lifts nothing. No hover lifts nothing.
	 */
	EConfirm LiftCatalogOnHover(int32 Row, const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted);

	/**
	 * After a legal put-down, write that piece's cell and facing onto the stronghold list.
	 * A piece lifted from the column is added. A piece that was already down is the entry that changes.
	 * A put-back is not written.
	 */
	bool WritePlaced(TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Furnishings);

	/** Q and wheel up are positive. E and wheel down are negative. Nothing held does nothing. */
	void Turn(int32 Steps);

	/** Esc while a piece is held, or while the browser is open. The mode stays on. */
	bool PutBack();

	const SolidStrongholdFurniture::FPlacedFurnishing& PieceAt(int32 Index) const;

	/** Local pose of one piece. A held piece uses the ghost, so its old cells stay empty. */
	bool DrawOf(int32 Index, FDraw& Out) const;

	/**
	 * True when both cells are on this floor, clear of the entrance, the captain, and other pieces.
	 * A bed fails when either cell fails. The ghost still exists when this is false.
	 */
	bool CanPlace(const SolidStrongholdFurniture::FPlacedFurnishing& Candidate) const;

	/** Intersect the floor plane. A miss of every cell is off the floor, a stair, or a landing. */
	bool Trace(const FVector& LocalOrigin, const FVector& LocalDirection, float MaxDistanceCm, FTrace& Out) const;

protected:
	virtual void BuildWidget() override;
	virtual int32 GetRowCount() const override;
	virtual FString GetRowLabel(int32 Row) const override;

	void ShowSelectedItem(const FString& Label);

	TWeakObjectPtr<UWorld> ShownWorld;
	TSharedPtr<STextBlock> SelectedItemLine;
	FString SelectedItemText = TEXT("Nothing selected");
	/** Pieces on the floor that was open when arrange turned on. The interior owns them. */
	TArray<TWeakObjectPtr<ASolidFurnishing>> ArrangeActors;
	/** The visit interior. The world owns it. */
	TWeakObjectPtr<ASolidStrongholdInterior> ArrangeRoom;
	/** The pointer is on the floor plane, off every furniture cell, while a piece is held. */
	bool bArrangeOffFloor = false;
	FVector ArrangeOffFloorLocal = FVector::ZeroVector;

	void SpawnHeldFurnishing();
	void DiscardSpareArrangeActors();
	/** Starts a floor display on that interior. */
	void BindArrangeRoom(ASolidStrongholdInterior* Interior);
	/** Records one piece already on that floor. */
	void AddArrangeActor(ASolidFurnishing* Piece);
	/** Binds the captain's floor and the pieces already on it. */
	void BindArrangeFloor(ASolidGameMode* GameMode);
	/** Hides the captain while arrange is on, and shows the captain when arrange is off. */
	void ApplyArrangeBody(UWorld* LiveWorld);
	/** The held piece is on the floor plane, off every furniture cell. */
	void SetHeldOffFloor(bool bOffFloor, const FVector& Local = FVector::ZeroVector);

private:
	bool Blocked(int32 X, int32 Y) const;
	int32 PieceOnCell(int32 X, int32 Y) const;
	void CloseBrowser();
	/** Adds the catalogue row as a held piece on that hex, or refuses a row at its limit. */
	EConfirm TakeCatalogRow(
		int32 Row,
		const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted,
		int32 X,
		int32 Y);

	bool bOn = false;
	TArray<SolidStrongholdFurniture::FPlacedFurnishing> Pieces;
	TArray<SolidStrongholdGrid::FHex> Cells;
	SolidStrongholdGrid::FCell Entrance;
	bool bHasEntrance = false;
	SolidStrongholdGrid::FCell Captain;
	bool bHasCaptain = false;
	float FloorHeight = 0.f;
	bool bHover = false;
	int32 HoverX = 0;
	int32 HoverY = 0;
	int32 Held = INDEX_NONE;
	/** The piece Confirm last put down. INDEX_NONE after a lift, a refusal, or a put-back. */
	int32 LastPlaced = INDEX_NONE;
	bool bBrowser = false;
	int32 BrowserX = 0;
	int32 BrowserY = 0;
	int32 Highlight = 0;
	int32 FloorLevel = 0;
	/** The held piece was lifted from the column and is not on the stronghold list yet. */
	bool bNewPiece = false;
	SolidStrongholdFurniture::FPlacedFurnishing Home;
	SolidStrongholdFurniture::FPlacedFurnishing GhostUsed;
};
