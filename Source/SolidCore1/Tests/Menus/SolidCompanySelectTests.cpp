#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCompanySelect.h"
#include "UI/SolidUiManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidCompanySelectPageTest,
	"SolidCore1.Menus.CompanySelect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidCompanySelectPageTest::RunTest(const FString& Parameters)
{
	FSolidCompanySelect Page;
	Page.SetCount(2);
	TestFalse(TEXT("no company is picked at the start"), Page.HasCompany());
	TestTrue(TEXT("New company is lit before a pick"), Page.IsNewLit());
	TestFalse(TEXT("OK stays dark before a pick"), Page.IsOkLit());
	TestTrue(TEXT("the list starts focused"), Page.IsListFocused());

	Page.Move(1);
	TestEqual(TEXT("Down picks the first company"), Page.GetIndex(), 0);
	TestTrue(TEXT("OK lights once a company is picked"), Page.IsOkLit());
	TestFalse(TEXT("New company goes dark once a company is picked"), Page.IsNewLit());

	Page.Move(1);
	TestEqual(TEXT("Down moves to the next company"), Page.GetIndex(), 1);
	Page.MoveGroup(1);
	TestTrue(TEXT("Right moves to the buttons"), Page.IsButtonFocused());
	TestEqual(TEXT("the lit button is OK"), Page.GetButton(), ESolidCompanySelectButton::Ok);
	TestTrue(TEXT("OK stays lit on the buttons"), Page.IsOkLit());

	Page.Move(1);
	TestEqual(TEXT("Down moves to New company"), Page.GetButton(), ESolidCompanySelectButton::New);
	TestTrue(TEXT("New company lights when focused"), Page.IsNewLit());
	Page.MoveGroup(-1);
	TestTrue(TEXT("Left returns to the list"), Page.IsListFocused());
	TestEqual(TEXT("the company pick stays"), Page.GetIndex(), 1);

	Page.SelectNumber(0);
	TestEqual(TEXT("a number key picks that company"), Page.GetIndex(), 0);
	TestEqual(TEXT("the new-company label"), FString(FSolidCompanySelect::NewLabel), FString(TEXT("New company")));
	TestTrue(TEXT("the company choice is a UI panel"), Page.GetWidget().IsValid());
	TestFalse(TEXT("a miss leaves the company choice"), Page.SelectAt(-1.f, -1.f));
	FSolidCompanyListRow Row;
	Row.CompanyName = TEXT("Ash");
	TArray<FSolidCompanyListRow> Rows;
	Rows.Add(Row);
	Page.SetRows(Rows);
	TestTrue(TEXT("the company name selects that row"), Page.SelectOptionWithText(TEXT("Ash")));
	TestEqual(TEXT("that name is the picked company"), Page.GetIndex(), 0);
	TestTrue(TEXT("New company selects that button"), Page.SelectOptionWithText(TEXT("New company")));
	TestTrue(TEXT("the buttons are focused"), Page.IsButtonFocused());
	TestFalse(TEXT("confirm without a game does not ask to hide"), Page.Confirm(nullptr).bHideSelf);
	Page.Open();
	Page.SelectButton(ESolidCompanySelectButton::Quit);
	const FSolidPanelResult QuitResult = Page.Confirm(nullptr);
	TestFalse(TEXT("Quit leaves the page up"), QuitResult.bHideSelf);
	TestEqual(TEXT("Quit asks the manager to quit"), static_cast<uint8>(QuitResult.Action), static_cast<uint8>(ESolidUiAction::Quit));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
