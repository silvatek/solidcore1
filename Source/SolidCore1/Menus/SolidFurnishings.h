#pragma once

#include "CoreMinimal.h"
#include "Strongholds/Furnishings/SolidArrange.h"
#include "UI/SolidUiPanel.h"
#include "Widgets/Text/STextBlock.h"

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
	bool HandleArrangeClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld);
	/** Nothing selected, or the name of the held piece. */
	const FString& SelectedItemLabel() const { return SelectedItemText; }

	/**
	 * The arrange floor this panel owns.
	 * Deprecated. Callers should ask the furnishings panel, and this method leaves during this story.
	 */
	FSolidArrange& DeprecatedArrange() { return Arrange; }
	const FSolidArrange& DeprecatedArrange() const { return Arrange; }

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
};
