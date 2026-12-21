#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "HUD/SolidHudTheme.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidHudThemeSightMarkerTest,
	"SolidCore1.HudTheme.SightMarker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidHudThemeSightMarkerTest::RunTest(const FString& Parameters)
{
	const SolidHudTheme::FSightMarkerChip Chip = SolidHudTheme::SightMarkerChip();
	TestTrue(TEXT("chip is wider than it is tall"), Chip.Width > Chip.Height * 1.2f);
	TestTrue(TEXT("ends are semicircles"), FMath::IsNearlyEqual(Chip.CornerRadius, Chip.Height * 0.5f));
	TestTrue(TEXT("fill is visible"), Chip.Fill.A > 0.2f);
	TestTrue(TEXT("fill is semi-transparent"), Chip.Fill.A < 0.75f);

	const SolidHudTheme::FFalconPlus Plus = SolidHudTheme::FalconPlus();
	TestTrue(TEXT("plus is wider than a bar"), Plus.Span > Plus.Thickness);
	TestTrue(TEXT("plus fits beside the bird"), Plus.Span < Chip.Height * 0.5f);
	TestTrue(TEXT("plus bar is solid"), Plus.Thickness >= 5.f);
	TestTrue(TEXT("plus is opaque"), FMath::IsNearlyEqual(Plus.Fill.A, 1.f));
	TestTrue(TEXT("plus is dark gray"),
		FMath::IsNearlyEqual(Plus.Fill.R, Plus.Fill.G) && FMath::IsNearlyEqual(Plus.Fill.G, Plus.Fill.B)
		&& Plus.Fill.R > 0.2f && Plus.Fill.R < 0.4f);
	TestTrue(TEXT("plus is darker than the chip"),
		Plus.Fill.R + Plus.Fill.G + Plus.Fill.B < Chip.Fill.R + Chip.Fill.G + Chip.Fill.B);

	const SolidHudTheme::FEagleGlobe Globe = SolidHudTheme::EagleGlobe();
	TestTrue(TEXT("globe is larger than the plus"), Globe.Size > Plus.Span);
	TestTrue(TEXT("globe fits beside the bird"), Globe.Size < Chip.Height);
	TestTrue(TEXT("globe meridians are opaque"), FMath::IsNearlyEqual(Globe.Meridian.A, 1.f));
	TestTrue(TEXT("globe uses the plus gray"),
		Globe.Meridian.Equals(Plus.Fill));

	const SolidHudTheme::FDebugPanel Debug = SolidHudTheme::DebugPanel();
	TestTrue(TEXT("debug fill matches the sight chip"), Debug.Fill.Equals(Chip.Fill));
	TestTrue(TEXT("debug fill is semi-transparent"), Debug.Fill.A < 0.75f);
	TestTrue(TEXT("debug corners are rounded"), Debug.CornerRadius > 0.f);
	TestTrue(TEXT("debug ink is the sight chip ink"), Debug.Ink.Equals(FLinearColor(0.12f, 0.08f, 0.05f, 1.f)));

	const SolidHudTheme::FHudChip Hud = SolidHudTheme::HudChip();
	TestTrue(TEXT("battle-plan fill matches the sight chip"), Hud.Fill.Equals(Chip.Fill));
	TestTrue(TEXT("battle-plan corners are rounded"), Hud.CornerRadius > 0.f);
	TestTrue(TEXT("battle-plan ink matches the debug ink"), Hud.Ink.Equals(Debug.Ink));

	const SolidHudTheme::FBattleBoard Board = SolidHudTheme::BattleBoard();
	TestTrue(TEXT("battle board fill matches the HUD chip"), Board.Fill.Equals(Hud.Fill));
	TestTrue(TEXT("battle board corners match the HUD chip"), FMath::IsNearlyEqual(Board.CornerRadius, Hud.CornerRadius));
	TestTrue(TEXT("battle board ink matches the HUD chip"), Board.Ink.Equals(Hud.Ink));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
