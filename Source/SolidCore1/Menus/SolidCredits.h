#pragma once

#include "CoreMinimal.h"
#include "UI/SolidUiPanel.h"
#include "Widgets/SWidget.h"

/**
 * Credits copy shown from the main menu. F10 or Close closes the panel.
 * Keep Fab attribution in sync with tools/fab-assets.json.
 */
namespace SolidCredits
{
	inline constexpr const TCHAR* ProjectAuthor = TEXT("Silvatek");
	inline constexpr const TCHAR* BuiltWith = TEXT("Cursor + Grok");
	inline constexpr const TCHAR* ToggleHint = TEXT("F10 to close");

	// Unreal Engine EULA section 7(a). The product has credits, so both notices are required.
	inline constexpr const TCHAR* EngineNotice = TEXT("SolidCore1 uses Unreal® Engine.");
	// One sentence, split so the credits box stays on screen. Read in order.
	inline constexpr const TCHAR* EngineTrademark =
		TEXT("Unreal® is a trademark or registered trademark of Epic Games, Inc.");
	inline constexpr const TCHAR* EngineTrademarkPlace =
		TEXT("in the United States of America and elsewhere.");
	inline constexpr const TCHAR* EngineCopyright =
		TEXT("Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.");
	// EULA section 4(c): a distributed product disclaims Epic's warranties and liability for the engine.
	inline constexpr const TCHAR* EngineDisclaimer =
		TEXT("Epic disclaims all representations, warranties, conditions, and liabilities for Unreal Engine.");

	inline constexpr const TCHAR* CcByLicense = TEXT("https://creativecommons.org/licenses/by/4.0/");

	inline constexpr const TCHAR* VikingCreator = TEXT("Art.Hiraeth");
	inline constexpr const TCHAR* VikingLicense = TEXT("Fab Standard (Personal / Professional)");
	inline constexpr const TCHAR* VikingListing =
		TEXT("https://www.fab.com/listings/ca4ba583-8d90-4069-b51f-50e694530b2f");

	inline constexpr const TCHAR* GrassCreator = TEXT("NoblesseOblige-No.1");
	inline constexpr const TCHAR* GrassLicense = TEXT("CC-BY");
	inline constexpr const TCHAR* GrassListing =
		TEXT("https://www.fab.com/listings/94bfee39-8d7d-409c-89c9-40433550ee3a");
	// The Fab listing is a GLB. The project uses that art as a Unreal material.
	inline constexpr const TCHAR* GrassChanges =
		TEXT("Changed: Unreal material made from the Fab GLB.");

	inline constexpr const TCHAR* VelociraptorCreator = TEXT("Ferocious Industries");
	inline constexpr const TCHAR* VelociraptorLicense = TEXT("Fab Standard (Personal / Professional)");
	inline constexpr const TCHAR* VelociraptorListing =
		TEXT("https://www.fab.com/listings/5d5fa3d3-4459-4677-be46-c686f733908c");

	inline constexpr const TCHAR* StylizedEnvironmentCreator = TEXT("Forge of Fantasy");
	inline constexpr const TCHAR* StylizedEnvironmentLicense = TEXT("CC-BY");
	inline constexpr const TCHAR* StylizedEnvironmentListing =
		TEXT("https://www.fab.com/listings/ba992476-1ad4-4138-b2b0-abc92326fa6e");

	void CollectLines(TArray<FString>& OutLines);

	inline constexpr const TCHAR* CloseLabel = TEXT("Close");
}

/** The credits panel. The copy stays on this panel. Open, close, and the widget come from the UI panel. */
class FSolidCredits : public FSolidUiPanel
{
protected:
	virtual void BuildWidget() override;
};
