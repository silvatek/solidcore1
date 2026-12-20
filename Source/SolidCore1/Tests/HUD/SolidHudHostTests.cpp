#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "HUD/SolidHudHost.h"
#include "HUD/SolidSightChip.h"
#include "SolidHUD.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidHudHostVisibilityTest,
	"SolidCore1.HUD.HostVisibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidHudHostVisibilityTest::RunTest(const FString& Parameters)
{
	TestEqual(
		TEXT("the HUD host ignores hits"),
		USolidHudHost::HudVisibility(),
		ESlateVisibility::HitTestInvisible);

	ASolidHUD* HUD = NewObject<ASolidHUD>();
	UTEST_NOT_NULL(TEXT("hud"), HUD);
	USolidHudHost* Host = HUD->GetHudHost();
	TestNull(TEXT("a HUD with no world has no host yet"), Host);
	TestEqual(
		TEXT("the sight chip ignores hits"),
		USolidSightChip::HudVisibility(),
		ESlateVisibility::HitTestInvisible);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
