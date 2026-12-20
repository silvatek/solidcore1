#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCredits.h"
#include "SolidUiManager.h"
#include "SolidUiPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiManagerTest,
	"SolidCore1.UI.Manager",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiManagerTest::RunTest(const FString& Parameters)
{
	FSolidUiManager Manager;
	TestFalse(TEXT("the manager starts with no panel"), Manager.IsShowing());
	TestNull(TEXT("an empty manager has no panel"), Manager.GetPanel());
	TestFalse(TEXT("the manager owns closed credits"), Manager.GetCredits().IsOpen());
	Manager.Hide();
	TestFalse(TEXT("hiding an empty manager leaves it empty"), Manager.IsShowing());

	Manager.ShowCredits(nullptr);
	TestTrue(TEXT("the manager shows the credits panel"), Manager.IsShowing());
	TestTrue(TEXT("the shown panel is the credits the manager owns"), Manager.GetPanel() == &Manager.GetCredits());
	TestTrue(TEXT("showing opens the panel"), Manager.GetCredits().IsOpen());
	TestTrue(TEXT("credits has a widget for the manager"), Manager.GetCredits().GetWidget().IsValid());

	Manager.Hide();
	TestFalse(TEXT("hiding clears the manager"), Manager.IsShowing());
	TestFalse(TEXT("hiding closes the panel"), Manager.GetCredits().IsOpen());

	Manager.ShowCredits(nullptr);
	TestFalse(TEXT("a miss leaves the panel up"), Manager.CloseAt(-1.f, -1.f));
	TestTrue(TEXT("the manager still shows credits after a miss"), Manager.IsShowing());
	Manager.Hide();

	TestTrue(TEXT("credits is a UI action"), Manager.TakeMenuAction(nullptr, ESolidMainMenuAction::ShowCredits));
	TestTrue(TEXT("that action shows credits"), Manager.IsShowing());
	TestTrue(TEXT("the shown panel is credits"), Manager.GetPanel() == &Manager.GetCredits());
	Manager.Hide();
	TestFalse(TEXT("journal stays a play action"), Manager.TakeMenuAction(nullptr, ESolidMainMenuAction::ShowJournal));
	TestFalse(TEXT("a play action leaves the manager closed"), Manager.IsShowing());

	Manager.ShowConfirmation(nullptr, TEXT("Exit the game?"));
	TestTrue(TEXT("the manager shows the confirmation panel"), Manager.IsShowing());
	TestTrue(TEXT("the shown panel is the confirmation the manager owns"), Manager.GetPanel() == &Manager.GetConfirmation());
	TestEqual(TEXT("the confirmation keeps its message"), Manager.GetConfirmation().GetMessage(), FString(TEXT("Exit the game?")));
	TestTrue(TEXT("OK is the selected button"), Manager.GetConfirmation().ClickButton(TEXT("OK")));
	Manager.Hide();
	TestFalse(TEXT("hiding closes the confirmation"), Manager.GetConfirmation().IsOpen());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
