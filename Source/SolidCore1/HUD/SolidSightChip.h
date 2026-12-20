#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SolidSightChip.generated.h"

/**
 * Top-right sight oval. True sight shows the eye. The other sights show the eagle,
 * with the Falcon plus or the Eagle globe beside it.
 * Clicks pass through to the world.
 */
UCLASS()
class SOLIDCORE1_API USolidSightChip : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Visible, and clicks pass through this chip. */
	static ESlateVisibility HudVisibility();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
};
