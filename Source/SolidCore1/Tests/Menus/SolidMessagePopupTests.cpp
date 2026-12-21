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
	FSolidMessagePopup Page;
	TestFalse(TEXT("the page starts closed"), Page.IsOpen());
	TestTrue(TEXT("a closed page has no id"), Page.GetId().IsEmpty());
	TestTrue(TEXT("a closed page has no text"), Page.GetText().IsEmpty());

	Page.Show(SolidMessages::IdKilledByMonsters, SolidMessages::TextFor(SolidMessages::IdKilledByMonsters));
	TestTrue(TEXT("the page opens on a line"), Page.IsOpen());
	TestEqual(TEXT("the page keeps the id"), Page.GetId(), FString(SolidMessages::IdKilledByMonsters));
	TestEqual(TEXT("the page keeps the line"), Page.GetText(), FString(TEXT("You are killed by monsters")));
	TestEqual(TEXT("the button reads Close"), FString(FSolidMessagePopup::CloseLabel), FString(TEXT("Close")));
	TestTrue(TEXT("the message is larger than the other popups"), FSolidMessagePopup::TextScale > 1.f);
	TestTrue(TEXT("the open page builds a widget"), Page.GetWidget().IsValid());
	TestTrue(TEXT("Close is on the page"), Page.ClickButton(FSolidMessagePopup::CloseLabel));
	TestTrue(TEXT("confirm asks the host to take the page down"), Page.Confirm(nullptr).bHideSelf);

	Page.Show(SolidMessages::IdDrivenFromVillage, TEXT(""));
	TestFalse(TEXT("an empty line leaves the page closed"), Page.IsOpen());

	Page.Show(SolidMessages::IdDrivenFromVillage, SolidMessages::TextFor(SolidMessages::IdDrivenFromVillage));
	Page.Close();
	TestFalse(TEXT("close hides the page"), Page.IsOpen());
	TestTrue(TEXT("close clears the id"), Page.GetId().IsEmpty());
	TestTrue(TEXT("close clears the text"), Page.GetText().IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
