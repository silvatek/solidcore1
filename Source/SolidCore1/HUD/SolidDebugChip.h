#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SolidDebugChip.generated.h"

/**
 * Top-left debug readout. F12 hides it. A panel that hides the HUD hides it.
 * Clicks pass through to the world.
 */
UCLASS()
class SOLIDCORE1_API USolidDebugChip : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Visible, and clicks pass through this chip. */
	static ESlateVisibility HudVisibility();

	/** Rebuilds the readout from the lines the HUD gathered this frame. */
	void Refresh(const TArray<FString>& Lines);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	TSharedPtr<SVerticalBox> LineBox;
	TSharedPtr<FSlateRoundedBoxBrush> ChipBrush;
};
