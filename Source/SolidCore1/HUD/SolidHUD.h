#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Menus/SolidMenuPointer.h"
#include "GameFramework/HUD.h"
#include "SolidStronghold.h"

#include "SolidHUD.generated.h"

class USolidHudHost;

UCLASS()
class SOLIDCORE1_API ASolidHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Debug-panel lines from the frame just drawn, without the key hints. Filled when that panel is hidden. */
	const TArray<FString>& GetDebugPanelLines() const { return DebugPanelLines; }

	/** The UMG root the HUD keeps on the viewport. Null until that host is created. */
	USolidHudHost* GetHudHost() const { return HudHost; }

	/** White "Playshot captured" at the top of the screen for 1.5 seconds. */
	void NotePlayshotCaptured();

	/** F12. The tech readout in the corner. Battle plans stay up either way. */
	void ToggleDebugPanel();

	/** F10 leaves an open HUD page. Esc closes it. */
	void HandleMenuKey();
	/** Rows from the choice list drawn this frame. Empty for the journal. */
	void SetChoicePointerRows(const TArray<SolidMenuPointer::FRow>& Rows);
	/**
	 * When a HUD choice list is open and the point hits a row, select it.
	 * A miss leaves the keyboard selection alone.
	 */
	bool SelectChoiceAt(float X, float Y);

	/** Empty clears the label. Shown beside the pointer while it rests on the cave opening. */
	void SetCavePassageTip(const FString& Tip);
	const FString& GetCavePassageTip() const { return CavePassageTip; }

	/** Catalog name of a pile within reach, or empty. A passage tip wins when both are set. */
	void SetForageTip(const FString& Tip);
	const FString& GetForageTip() const { return ForageTip; }

protected:
	void EnsureHudHost();
	void RemoveHudHost();
	void EnsurePointerMark();
	void RemovePointerMark();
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

	/** Tech readout (build, FPS, pawn, terrain). On until F12. */
	UPROPERTY(VisibleAnywhere, Category = "HUD")
	bool bShowDebugPanel = true;

	/** UMG root for always-visible HUD chips. The HUD creates it, keeps it, and takes it down. */
	UPROPERTY()
	TObjectPtr<USolidHudHost> HudHost;

	/** Bronze pointer widget has been added above the viewport panels. */
	bool bPointerMarkAdded = false;

	/** Stronghold name and "Click to enter", "Leave stronghold", a lair line, or empty when the pointer is elsewhere. */
	FString CavePassageTip;

	/** Stick or Pitch, or empty when the pointer is not over a pile within reach. */
	FString ForageTip;
};
