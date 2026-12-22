#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCredits.h"
#include "SolidUiPanel.h"
#include "UI/SolidUiManager.h"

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

	TestTrue(TEXT("the panel builds its widget"), Panel.GetWidget().IsValid());
	TestFalse(TEXT("a point off the Close button misses"), Panel.CloseContains(-1.f, -1.f));

	bool bClosed = false;
	Panel.SetCloseHandler([&bClosed]()
	{
		bClosed = true;
	});
	Panel.CloseContains(0.f, 0.f);
	TestFalse(TEXT("a miss leaves the close handler quiet"), bClosed);

	TestFalse(TEXT("a missing label presses nothing"), Panel.ClickButton(TEXT("Missing")));
	TestFalse(TEXT("a missing label leaves the close handler quiet"), bClosed);
	TestTrue(TEXT("Close presses the credits button"), Panel.ClickButton(TEXT("Close")));
	TestTrue(TEXT("that press asks the host to close"), bClosed);

	const FSolidPanelResult Result = Panel.Confirm(nullptr);
	TestFalse(TEXT("confirm leaves the panel up"), Result.bHideSelf);
	TestEqual(TEXT("confirm asks for no follow-up"), static_cast<uint8>(Result.Action), static_cast<uint8>(ESolidUiAction::None));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
