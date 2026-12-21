#pragma once

#include "CoreMinimal.h"

/**
 * HUD chip look: the sight fill, rounded corners, and dark ink.
 * The debug readout, the battle-plan list, and the battle board use that chip.
 */
namespace SolidHudTheme
{
	/** Top-right sight marker. Wider than it is tall, with fully round ends, so the chip is an oval. */
	struct FSightMarkerChip
	{
		float Width = 72.f;
		float Height = 44.f;
		/** Half the height: the short sides become semicircles. */
		float CornerRadius = 22.f;
		FLinearColor Fill = FLinearColor(0.96f, 0.93f, 0.86f, 0.5f);
	};

	inline FSightMarkerChip SightMarkerChip()
	{
		FSightMarkerChip Chip;
		Chip.Width = 72.f;
		Chip.Height = 44.f;
		Chip.CornerRadius = Chip.Height * 0.5f;
		Chip.Fill = FLinearColor(0.96f, 0.93f, 0.86f, 0.5f);
		return Chip;
	}

	/** HUD chip: sight fill, rounded corners, dark ink. Debug readout, battle-plan list, and battle board. */
	struct FHudChip
	{
		float CornerRadius = 12.f;
		FLinearColor Fill = FLinearColor(0.96f, 0.93f, 0.86f, 0.5f);
		FLinearColor Ink = FLinearColor(0.12f, 0.08f, 0.05f, 1.f);
	};

	inline FHudChip HudChip()
	{
		FHudChip Chip;
		Chip.CornerRadius = 12.f;
		Chip.Fill = SightMarkerChip().Fill;
		Chip.Ink = FLinearColor(0.12f, 0.08f, 0.05f, 1.f);
		return Chip;
	}

	/** Top-left debug readout. Same chip as the battle-plan list. */
	using FDebugPanel = FHudChip;

	/** Right-hand battle board. Same chip as the debug readout. */
	using FBattleBoard = FHudChip;

	inline FBattleBoard BattleBoard()
	{
		return HudChip();
	}

	inline FDebugPanel DebugPanel()
	{
		return HudChip();
	}

	/** Solid plus behind the Falcon bird. Two bars, not a font glyph. */
	struct FFalconPlus
	{
		float Span = 16.f;
		float Thickness = 5.f;
		float CornerRadius = 1.5f;
		FLinearColor Fill = FLinearColor(0.28f, 0.28f, 0.28f, 1.f);
	};

	inline FFalconPlus FalconPlus()
	{
		FFalconPlus Plus;
		Plus.Span = 16.f;
		Plus.Thickness = 5.f;
		Plus.CornerRadius = 1.5f;
		Plus.Fill = FLinearColor(0.28f, 0.28f, 0.28f, 1.f);
		return Plus;
	}

	/** Wireframe globe behind the Eagle bird. Same dark gray as the Falcon plus. */
	struct FEagleGlobe
	{
		float Size = 18.f;
		float Line = 1.4f;
		FLinearColor Meridian = FLinearColor(0.28f, 0.28f, 0.28f, 1.f);
	};

	inline FEagleGlobe EagleGlobe()
	{
		FEagleGlobe Globe;
		Globe.Size = 18.f;
		Globe.Line = 1.4f;
		Globe.Meridian = FalconPlus().Fill;
		return Globe;
	}
}
