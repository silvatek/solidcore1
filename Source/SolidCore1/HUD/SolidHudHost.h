#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SolidHudHost.generated.h"

/**
 * Root UMG panel for always-visible HUD chips.
 * The HUD creates it, keeps it on the viewport, and takes it down.
 * Clicks pass through to the world.
 */
class UCanvasPanelSlot;
class USolidBattlePlanChip;
class USolidDebugChip;
class USolidSightChip;
class USolidSquad;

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

	/**
	 * Shows the battle-plan list under the debug readout when the squad has two or more plans.
	 * BelowTech is the Y just under that readout. A panel that hides the HUD hides the list.
	 * The stronghold hides the list.
	 */
	void SetBattlePlanChip(const USolidSquad* Squad, float BelowTech, bool bHudHidden, bool bInStronghold);

	/** The battle-plan chip on this host. Null until the chip has been shown. */
	USolidBattlePlanChip* GetBattlePlanChip() const { return BattlePlanChip; }

	/**
	 * Shows or hides the top-left debug readout.
	 * Returns the Y just under that readout, or 12 when the readout is hidden.
	 */
	float SetDebugChip(const TArray<FString>& Lines, bool bVisible);

	/** The debug chip on this host. Null until the chip has been shown. */
	USolidDebugChip* GetDebugChip() const { return DebugChip; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	void EnsureSightChip();
	void EnsureBattlePlanChip();
	void EnsureDebugChip();

	/** Top-right sight oval. The host creates it and keeps it. */
	UPROPERTY()
	TObjectPtr<USolidSightChip> SightChip;

	/** Top-left battle-plan list. The host creates it and keeps it. */
	UPROPERTY()
	TObjectPtr<USolidBattlePlanChip> BattlePlanChip;

	/** Canvas slot for the battle-plan list, so the host can place it under the debug readout. */
	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> BattlePlanSlot;

	/** Top-left debug readout. The host creates it and keeps it. */
	UPROPERTY()
	TObjectPtr<USolidDebugChip> DebugChip;
};
