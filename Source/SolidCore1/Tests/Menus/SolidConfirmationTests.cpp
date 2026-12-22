#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Menus/SolidConfirmation.h"
#include "UI/SolidUiManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidConfirmationTest,
	"SolidCore1.Confirmation.Dialog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidConfirmationTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("OK"), FString(FSolidConfirmation::Label(ESolidConfirmationButton::Ok)), FString(TEXT("OK")));
	TestEqual(
		TEXT("Cancel"),
		FString(FSolidConfirmation::Label(ESolidConfirmationButton::Cancel)),
		FString(TEXT("Cancel")));

	FSolidConfirmation Dialog;
	TestFalse(TEXT("starts closed"), Dialog.IsOpen());

	Dialog.Open(TEXT("Leave the cave?"));
	TestTrue(TEXT("opens"), Dialog.IsOpen());
	TestEqual(TEXT("message"), Dialog.GetMessage(), FString(TEXT("Leave the cave?")));
	TestEqual(
		TEXT("OK starts highlighted"),
		static_cast<uint8>(Dialog.GetButton()),
		static_cast<uint8>(ESolidConfirmationButton::Ok));

	Dialog.Move(1);
	TestEqual(
		TEXT("move reaches Cancel"),
		static_cast<uint8>(Dialog.GetButton()),
		static_cast<uint8>(ESolidConfirmationButton::Cancel));
	Dialog.Move(1);
	TestEqual(
		TEXT("move wraps to OK"),
		static_cast<uint8>(Dialog.GetButton()),
		static_cast<uint8>(ESolidConfirmationButton::Ok));
	Dialog.Move(-1);
	TestEqual(
		TEXT("move wraps to Cancel"),
		static_cast<uint8>(Dialog.GetButton()),
		static_cast<uint8>(ESolidConfirmationButton::Cancel));

	Dialog.Select(ESolidConfirmationButton::Ok);
	TestEqual(
		TEXT("selects OK"),
		static_cast<uint8>(Dialog.GetButton()),
		static_cast<uint8>(ESolidConfirmationButton::Ok));

	Dialog.Close();
	TestFalse(TEXT("closes"), Dialog.IsOpen());
	Dialog.Open(TEXT("Exit the game?"));
	TestEqual(
		TEXT("opening highlights OK again"),
		static_cast<uint8>(Dialog.GetButton()),
		static_cast<uint8>(ESolidConfirmationButton::Ok));
	TestTrue(TEXT("the confirmation builds its widget"), Dialog.GetWidget().IsValid());
	TestTrue(TEXT("OK is the selected button"), Dialog.ClickButton(TEXT("OK")));
	TestTrue(TEXT("Cancel is the unselected button"), Dialog.ClickButton(TEXT("Cancel")));
	TestEqual(
		TEXT("that press selects Cancel"),
		static_cast<uint8>(Dialog.GetButton()),
		static_cast<uint8>(ESolidConfirmationButton::Cancel));

	const FSolidPanelResult CancelResult = Dialog.Confirm(nullptr);
	TestTrue(TEXT("Cancel asks the host to take the page down"), CancelResult.bHideSelf);
	TestEqual(TEXT("Cancel asks for no follow-up"), static_cast<uint8>(CancelResult.Action), static_cast<uint8>(ESolidUiAction::None));
	Dialog.Select(ESolidConfirmationButton::Ok);
	const FSolidPanelResult OkResult = Dialog.Confirm(nullptr);
	TestTrue(TEXT("OK asks the host to take the page down"), OkResult.bHideSelf);
	TestEqual(TEXT("OK asks the manager to quit"), static_cast<uint8>(OkResult.Action), static_cast<uint8>(ESolidUiAction::Quit));
	return true;
}

#endif
