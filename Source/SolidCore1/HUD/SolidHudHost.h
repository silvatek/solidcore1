#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SolidHudHost.generated.h"

/**
 * Root UMG panel for always-visible HUD chips.
 * The HUD creates it, keeps it on the viewport, and takes it down.
 * Clicks pass through to the world.
 */
class USolidSightChip;

UCLASS()
class SOLIDCORE1_API USolidHudHost : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Visible, and clicks pass through this panel and its children. */
	static ESlateVisibility HudVisibility();

	/** Shows or hides the top-right sight oval. The host creates that chip the first time it is shown. */
	void SetSightChipVisible(bool bVisible);

	/** The sight chip on this host. Null until the chip has been shown. */
	USolidSightChip* GetSightChip() const { return SightChip; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	void EnsureSightChip();

	/** Top-right sight oval. The host creates it and keeps it. */
	UPROPERTY()
	TObjectPtr<USolidSightChip> SightChip;
};
