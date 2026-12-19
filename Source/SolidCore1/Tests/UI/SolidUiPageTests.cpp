#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCredits.h"
#include "SolidUiPage.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiPageTest,
	"SolidCore1.UI.Page",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiPageTest::RunTest(const FString& Parameters)
{
	FSolidCredits Credits;
	FSolidUiPage& Page = Credits;
	TestFalse(TEXT("a page starts closed"), Page.IsOpen());
	Page.Open();
	TestTrue(TEXT("open shows the page"), Page.IsOpen());
	TestTrue(TEXT("the credits page is that open page"), Credits.IsOpen());
	Page.Close();
	TestFalse(TEXT("close hides the page"), Page.IsOpen());
	TestFalse(TEXT("the credits page is closed with it"), Credits.IsOpen());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
