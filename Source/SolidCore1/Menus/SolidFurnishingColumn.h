#pragma once

#include "CoreMinimal.h"
#include "UI/SolidUiPanel.h"

/**
 * The furnishing column. It lists the furniture catalogue while arrange is open.
 * The highlight and the choice come from the UI panel.
 */
class FSolidFurnishingColumn : public FSolidUiPanel
{
public:
	/** The column sits beside arrange. Play continues while it is up. */
	virtual bool IsOverlay() const override;
	virtual bool Refresh(UWorld* LiveWorld) override;
	/** True when the pointer ray hits an arrange sign. That click toggles arrange. */
	bool HandleArrangeSignClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld, bool bOverlay);
	/**
	 * While arranging, a world click updates the pointer, lifts the chosen catalog row,
	 * or confirms the placement. False when arrange is off.
	 */
	bool HandleArrangeClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld);

protected:
	virtual void BuildWidget() override;
	virtual int32 GetRowCount() const override;
	virtual FString GetRowLabel(int32 Row) const override;
};
