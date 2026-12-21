#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "HUD/SolidHudManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidHudManagerToggleTest,
	"SolidCore1.HUD.ManagerToggle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidHudManagerToggleTest::RunTest(const FString& Parameters)
{
	USolidHudManager* Manager = NewObject<USolidHudManager>();
	UTEST_NOT_NULL(TEXT("hud manager"), Manager);

	Manager->BindInput(nullptr);
	Manager->ToggleDebugPanelFromInput();
	Manager->UnbindInput();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
