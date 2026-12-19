#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCredits.h"
#include "SolidUiPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiPanelTest,
	"SolidCore1.UI.Panel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiPanelTest::RunTest(const FString& Parameters)
{
	FSolidCredits Credits;
	FSolidUiPanel& Panel = Credits;
	TestFalse(TEXT("a panel starts closed"), Panel.IsOpen());
	Panel.Open();
	TestTrue(TEXT("open shows the panel"), Panel.IsOpen());
	TestTrue(TEXT("the credits panel is that open panel"), Credits.IsOpen());
	Panel.Close();
	TestFalse(TEXT("close hides the panel"), Panel.IsOpen());
	TestFalse(TEXT("the credits panel is closed with it"), Credits.IsOpen());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
