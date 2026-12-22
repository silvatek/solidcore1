#pragma once

#include "CoreMinimal.h"
#include "Strongholds/Furnishings/SolidArrange.h"
#include "UI/SolidUiPanel.h"
#include "Widgets/Text/STextBlock.h"

class ASolidFurnishing;
class ASolidGameMode;
class ASolidStrongholdInterior;

/**
 * The furnishings panel. It lists the furniture catalogue while arrange is open.
 * The highlight and the choice come from the UI panel.
 */
class FSolidFurnishings : public FSolidUiPanel
{
public:
	inline static constexpr const TCHAR* CloseLabel = TEXT("Close");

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
	/** A click on a column row. False when that kind is at its limit, or the column is closed. */
	bool LiftFurnishingCatalog(int32 Row);
	/** Left click on the captain's floor. */
	void ConfirmArrangeFurniture();
	/** Up and Down. False when the column is closed. */
	bool MoveFurnishingBrowser(int32 Steps);
	/** Q and wheel up are positive. E and wheel down are negative. */
	void TurnArrangeFurniture(int32 Steps);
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
	bool IsHoldingFurnishing() const { return Arrange.IsHolding(); }
	/** Catalog name of the held piece. Empty when nothing is held. */
	const TCHAR* HeldFurnishingName() const;
	/** An empty hex opened the furnishing column. */
	bool IsFurnishingBrowserOpen() const { return Arrange.IsBrowserOpen(); }
	/** Catalogue row lit in the column. */
	int32 FurnishingBrowserHighlight() const { return Arrange.CatalogHighlight(); }
	/** Catalog name beside the pointer. Empty when the hex is bare. */
	const TCHAR* ArrangeHoverName() const { return Arrange.HoverName(); }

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

protected:
	virtual void BuildWidget() override;
	virtual int32 GetRowCount() const override;
	virtual FString GetRowLabel(int32 Row) const override;

	void ShowSelectedItem(const FString& Label);

	TWeakObjectPtr<UWorld> ShownWorld;
	TSharedPtr<STextBlock> SelectedItemLine;
	FString SelectedItemText = TEXT("Nothing selected");
	/** The floor, the held piece, and the put-down rules for this panel. */
	FSolidArrange Arrange;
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
};
