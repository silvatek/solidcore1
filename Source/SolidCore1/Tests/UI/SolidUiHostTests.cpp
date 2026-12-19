#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCredits.h"
#include "SolidUiHost.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiHostTest,
	"SolidCore1.UI.Host",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiHostTest::RunTest(const FString& Parameters)
{
	FSolidUiHost Host;
	FSolidCredits Credits;
	TestFalse(TEXT("the host starts with no panel"), Host.IsShowing());
	TestNull(TEXT("an empty host has no panel"), Host.GetPanel());
	Host.Hide();
	TestFalse(TEXT("hiding an empty host leaves it empty"), Host.IsShowing());

	Host.Show(nullptr, Credits);
	TestTrue(TEXT("the host shows the credits panel"), Host.IsShowing());
	TestTrue(TEXT("the shown panel is credits"), Host.GetPanel() == &Credits);
	TestTrue(TEXT("showing opens the panel"), Credits.IsOpen());
	TestTrue(TEXT("credits has a widget for the host"), Credits.GetWidget().IsValid());

	Host.Hide();
	TestFalse(TEXT("hiding clears the host"), Host.IsShowing());
	TestFalse(TEXT("hiding closes the panel"), Credits.IsOpen());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
