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
	FSolidCompanySelect CompanySelect;
	CompanySelect.SetCount(2);
	TestFalse(TEXT("no company is picked at the start"), CompanySelect.HasCompany());
	TestTrue(TEXT("New company is lit before a pick"), CompanySelect.IsNewLit());
	TestFalse(TEXT("OK stays dark before a pick"), CompanySelect.IsOkLit());
	TestTrue(TEXT("the list starts focused"), CompanySelect.IsListFocused());

	CompanySelect.Move(1);
	TestEqual(TEXT("Down picks the first company"), CompanySelect.GetIndex(), 0);
	TestTrue(TEXT("OK lights once a company is picked"), CompanySelect.IsOkLit());
	TestFalse(TEXT("New company goes dark once a company is picked"), CompanySelect.IsNewLit());

	CompanySelect.Move(1);
	TestEqual(TEXT("Down moves to the next company"), CompanySelect.GetIndex(), 1);
	CompanySelect.MoveGroup(1);
	TestTrue(TEXT("Right moves to the buttons"), CompanySelect.IsButtonFocused());
	TestEqual(TEXT("the lit button is OK"), CompanySelect.GetButton(), ESolidCompanySelectButton::Ok);
	TestTrue(TEXT("OK stays lit on the buttons"), CompanySelect.IsOkLit());

	CompanySelect.Move(1);
	TestEqual(TEXT("Down moves to New company"), CompanySelect.GetButton(), ESolidCompanySelectButton::New);
	TestTrue(TEXT("New company lights when focused"), CompanySelect.IsNewLit());
	CompanySelect.MoveGroup(-1);
	TestTrue(TEXT("Left returns to the list"), CompanySelect.IsListFocused());
	TestEqual(TEXT("the company pick stays"), CompanySelect.GetIndex(), 1);

	CompanySelect.SelectNumber(0);
	TestEqual(TEXT("a number key picks that company"), CompanySelect.GetIndex(), 0);
	TestEqual(TEXT("the new-company label"), FString(FSolidCompanySelect::NewLabel), FString(TEXT("New company")));
	TestTrue(TEXT("the company choice is a UI panel"), CompanySelect.GetWidget().IsValid());
	TestFalse(TEXT("a miss leaves the company choice"), CompanySelect.SelectAt(-1.f, -1.f));
	FSolidCompanyListRow Row;
	Row.CompanyName = TEXT("Ash");
	TArray<FSolidCompanyListRow> Rows;
	Rows.Add(Row);
	CompanySelect.SetRows(Rows);
	TestTrue(TEXT("the company name selects that row"), CompanySelect.SelectOptionWithText(TEXT("Ash")));
	TestEqual(TEXT("that name is the picked company"), CompanySelect.GetIndex(), 0);
	TestTrue(TEXT("New company selects that button"), CompanySelect.SelectOptionWithText(TEXT("New company")));
	TestTrue(TEXT("the buttons are focused"), CompanySelect.IsButtonFocused());
	TestFalse(TEXT("confirm without a game does not ask to hide"), CompanySelect.Confirm(nullptr).bHideSelf);
	CompanySelect.Open();
	CompanySelect.SelectButton(ESolidCompanySelectButton::Quit);
	const FSolidPanelResult QuitResult = CompanySelect.Confirm(nullptr);
	TestFalse(TEXT("Quit leaves the page up"), QuitResult.bHideSelf);
	TestEqual(TEXT("Quit asks the manager to quit"), static_cast<uint8>(QuitResult.Action), static_cast<uint8>(ESolidUiAction::Quit));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
