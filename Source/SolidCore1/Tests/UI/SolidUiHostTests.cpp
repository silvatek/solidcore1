#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidUiHost.h"
#include "Widgets/SNullWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiHostTest,
	"SolidCore1.UI.Host",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiHostTest::RunTest(const FString& Parameters)
{
	FSolidUiHost Host;
	TestFalse(TEXT("the host starts with no page"), Host.IsShowing());
	Host.Hide();
	TestFalse(TEXT("hiding an empty host leaves it empty"), Host.IsShowing());
	Host.Show(nullptr, SNullWidget::NullWidget);
	TestFalse(TEXT("a missing world shows no page"), Host.IsShowing());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
