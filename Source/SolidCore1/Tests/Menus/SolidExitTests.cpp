#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Menus/SolidConfirmation.h"
#include "Menus/SolidExit.h"
#include "Menus/SolidMainMenu.h"
#include "UI/SolidUiManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidExitMenuTest,
	"SolidCore1.Exit.Menu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidExitMenuTest::RunTest(const FString& Parameters)
{
	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	int32 ExitIndex = INDEX_NONE;
	int32 CreditsIndex = INDEX_NONE;
	int32 QuitRows = 0;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		if (Entries[Index].Label == TEXT("Exit Game"))
		{
			ExitIndex = Index;
		}
		if (Entries[Index].Item == ESolidMainMenuItem::Credits)
		{
			CreditsIndex = Index;
		}
		if (SolidMainMenu::ActionForItem(Entries[Index].Item) == ESolidMainMenuAction::Quit)
		{
			++QuitRows;
		}
	}

	TestTrue(TEXT("Exit Game is listed"), ExitIndex != INDEX_NONE);
	TestEqual(TEXT("Exit Game is last"), ExitIndex, Entries.Num() - 1);
	TestEqual(TEXT("Credits is the row before Exit Game"), CreditsIndex, ExitIndex - 1);
	TestEqual(TEXT("only Exit Game quits"), QuitRows, 1);
	if (ExitIndex == INDEX_NONE)
	{
		return false;
	}

	TestEqual(
		TEXT("exit item"),
		static_cast<uint8>(Entries[ExitIndex].Item),
		static_cast<uint8>(ESolidMainMenuItem::ExitGame));
	TestEqual(TEXT("prompt"), FString(SolidExit::Prompt()), FString(TEXT("Exit the game?")));
	TestEqual(TEXT("ok"), FString(FSolidConfirmation::Label(ESolidConfirmationButton::Ok)), FString(TEXT("OK")));
	TestEqual(TEXT("cancel"), FString(FSolidConfirmation::Label(ESolidConfirmationButton::Cancel)), FString(TEXT("Cancel")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidExitRequestTest,
	"SolidCore1.Exit.Request",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidExitRequestTest::RunTest(const FString& Parameters)
{
	const SolidExit::FRequest Pie = SolidExit::RequestForYes(true, true);
	TestTrue(TEXT("a PIE yes asks to quit"), Pie.bQuitGame);
	TestTrue(TEXT("a PIE yes also asks to close the editor"), Pie.bCloseEditor);

	const SolidExit::FRequest PieBlocked = SolidExit::RequestForYes(true, false);
	TestTrue(TEXT("a PIE yes still asks to quit when the editor cannot close"), PieBlocked.bQuitGame);
	TestFalse(TEXT("a blocked editor is not closed"), PieBlocked.bCloseEditor);

	const SolidExit::FRequest Game = SolidExit::RequestForYes(false, true);
	TestTrue(TEXT("a game outside the editor asks to quit"), Game.bQuitGame);
	TestFalse(TEXT("a game outside the editor does not close the editor"), Game.bCloseEditor);

	const SolidExit::FRequest Plain = SolidExit::RequestForYes(false, false);
	TestTrue(TEXT("yes asks to quit"), Plain.bQuitGame);
	TestFalse(TEXT("yes does not close the editor"), Plain.bCloseEditor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidExitConfirmTest,
	"SolidCore1.Exit.Confirm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidExitConfirmTest::RunTest(const FString& Parameters)
{
	USolidUiManager* HostObject = NewObject<USolidUiManager>();
	UTEST_NOT_NULL(TEXT("ui manager"), HostObject);
	USolidUiManager& Host = *HostObject;
	TestFalse(TEXT("confirmation starts closed"), Host.GetConfirmation().IsOpen());
	Host.GetConfirmation().Open(SolidExit::Prompt());
	Host.PerformUiAction(ESolidUiAction::ShowConfirmation);
	TestTrue(TEXT("Exit Game asks"), Host.GetConfirmation().IsOpen());
	TestTrue(TEXT("the shown panel is the confirmation"), Host.GetPanel() == &Host.GetConfirmation());
	TestEqual(TEXT("the prompt is the exit question"), Host.GetConfirmation().GetMessage(), FString(SolidExit::Prompt()));
	TestEqual(TEXT("OK is selected"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Ok));

	Host.GetConfirmation().Move(1);
	TestEqual(TEXT("move selects Cancel"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Cancel));
	Host.GetConfirmation().Move(1);
	TestEqual(TEXT("move wraps to OK"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Ok));
	Host.GetConfirmation().Move(-1);
	TestEqual(TEXT("move wraps to Cancel"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Cancel));
	Host.GetConfirmation().Move(-1);
	TestEqual(TEXT("move wraps to OK"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Ok));

	TestTrue(TEXT("a click selects Cancel"), Host.GetConfirmation().ClickButton(TEXT("Cancel")));
	TestTrue(TEXT("that click is waiting to confirm"), Host.GetConfirmation().TakeChosen());
	TestEqual(TEXT("Cancel is selected"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Cancel));
	TestTrue(TEXT("Cancel is the unselected button"), Host.GetConfirmation().ClickButton(TEXT("Cancel")));
	Host.Hide();
	TestFalse(TEXT("Cancel closes the confirmation"), Host.GetConfirmation().IsOpen());
	TestFalse(TEXT("hiding clears the host"), Host.IsOverlaid());

	Host.GetConfirmation().Open(SolidExit::Prompt());
	Host.PerformUiAction(ESolidUiAction::ShowConfirmation);
	Host.GetConfirmation().Select(ESolidConfirmationButton::Ok);
	TestEqual(TEXT("key 1 selects OK"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Ok));
	Host.Hide();
	TestFalse(TEXT("OK closes the confirmation"), Host.GetConfirmation().IsOpen());

	Host.GetConfirmation().Open(SolidExit::Prompt());
	Host.PerformUiAction(ESolidUiAction::ShowConfirmation);
	Host.GetConfirmation().Select(ESolidConfirmationButton::Cancel);
	TestEqual(TEXT("key 2 selects Cancel"), static_cast<int32>(Host.GetConfirmation().GetButton()), static_cast<int32>(ESolidConfirmationButton::Cancel));
	Host.Hide();
	TestFalse(TEXT("Esc leaves the game running"), Host.GetConfirmation().IsOpen());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
