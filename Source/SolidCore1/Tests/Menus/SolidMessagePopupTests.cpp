#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidMessagePopup.h"
#include "SolidMessages.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidMessagePopupPageTest,
	"SolidCore1.Menus.MessagePopup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidMessagePopupPageTest::RunTest(const FString& Parameters)
{
	FSolidMessagePopup MessagePopup;
	TestFalse(TEXT("the page starts closed"), MessagePopup.IsOpen());
	TestTrue(TEXT("a closed page has no id"), MessagePopup.GetId().IsEmpty());
	TestTrue(TEXT("a closed page has no text"), MessagePopup.GetText().IsEmpty());

	MessagePopup.Show(SolidMessages::IdKilledByMonsters, SolidMessages::TextFor(SolidMessages::IdKilledByMonsters));
	TestTrue(TEXT("the page opens on a line"), MessagePopup.IsOpen());
	TestEqual(TEXT("the page keeps the id"), MessagePopup.GetId(), FString(SolidMessages::IdKilledByMonsters));
	TestEqual(TEXT("the page keeps the line"), MessagePopup.GetText(), FString(TEXT("You are killed by monsters")));
	TestEqual(TEXT("the button reads Close"), FString(FSolidMessagePopup::CloseLabel), FString(TEXT("Close")));
	TestTrue(TEXT("the message is larger than the other popups"), FSolidMessagePopup::TextScale > 1.f);
	TestTrue(TEXT("the open page builds a widget"), MessagePopup.GetWidget().IsValid());
	TestTrue(TEXT("Close is on the page"), MessagePopup.ClickButton(FSolidMessagePopup::CloseLabel));
	TestTrue(TEXT("confirm asks the host to take the page down"), MessagePopup.Confirm(nullptr).bHideSelf);

	MessagePopup.Show(SolidMessages::IdDrivenFromVillage, TEXT(""));
	TestFalse(TEXT("an empty line leaves the page closed"), MessagePopup.IsOpen());

	MessagePopup.Show(SolidMessages::IdDrivenFromVillage, SolidMessages::TextFor(SolidMessages::IdDrivenFromVillage));
	MessagePopup.Close();
	TestFalse(TEXT("close hides the page"), MessagePopup.IsOpen());
	TestTrue(TEXT("close clears the id"), MessagePopup.GetId().IsEmpty());
	TestTrue(TEXT("close clears the text"), MessagePopup.GetText().IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
