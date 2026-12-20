#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCredits.h"
#include "SolidUiHost.h"
#include "SolidUiPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiHostTest,
	"SolidCore1.UI.Host",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiHostTest::RunTest(const FString& Parameters)
{
	FSolidUiHost Host;
	TestFalse(TEXT("the host starts with no panel"), Host.IsShowing());
	TestNull(TEXT("an empty host has no panel"), Host.GetPanel());
	TestFalse(TEXT("the host owns closed credits"), Host.GetCredits().IsOpen());
	Host.Hide();
	TestFalse(TEXT("hiding an empty host leaves it empty"), Host.IsShowing());

	Host.ShowCredits(nullptr);
	TestTrue(TEXT("the host shows the credits panel"), Host.IsShowing());
	TestTrue(TEXT("the shown panel is the credits the host owns"), Host.GetPanel() == &Host.GetCredits());
	TestTrue(TEXT("showing opens the panel"), Host.GetCredits().IsOpen());
	TestTrue(TEXT("credits has a widget for the host"), Host.GetCredits().GetWidget().IsValid());

	Host.Hide();
	TestFalse(TEXT("hiding clears the host"), Host.IsShowing());
	TestFalse(TEXT("hiding closes the panel"), Host.GetCredits().IsOpen());

	Host.ShowCredits(nullptr);
	TestFalse(TEXT("a miss leaves the panel up"), Host.CloseAt(-1.f, -1.f));
	TestTrue(TEXT("the host still shows credits after a miss"), Host.IsShowing());
	Host.Hide();

	Host.ShowConfirmation(nullptr, TEXT("Exit the game?"));
	TestTrue(TEXT("the host shows the confirmation panel"), Host.IsShowing());
	TestTrue(TEXT("the shown panel is the confirmation the host owns"), Host.GetPanel() == &Host.GetConfirmation());
	TestEqual(TEXT("the confirmation keeps its message"), Host.GetConfirmation().GetMessage(), FString(TEXT("Exit the game?")));
	TestTrue(TEXT("OK is the selected button"), Host.GetConfirmation().ClickButton(TEXT("OK")));
	Host.Hide();
	TestFalse(TEXT("hiding closes the confirmation"), Host.GetConfirmation().IsOpen());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
