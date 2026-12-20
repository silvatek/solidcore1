#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SolidBattlePlanChip.generated.h"

class USolidSquad;

/**
 * Top-left battle-plan list. The list shows when the squad has two or more plans on keys.
 * Clicks pass through to the world.
 */
UCLASS()
class SOLIDCORE1_API USolidBattlePlanChip : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Visible, and clicks pass through this chip. */
	static ESlateVisibility HudVisibility();

	/** Rebuilds the title, the eight keys, and the active mark from the squad. */
	void Refresh(const USolidSquad* Squad);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	TSharedPtr<SVerticalBox> LineBox;
	TSharedPtr<FSlateRoundedBoxBrush> ChipBrush;
};
