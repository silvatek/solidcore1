#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidUiLook.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiLookTest,
	"SolidCore1.UI.Look",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiLookTest::RunTest(const FString& Parameters)
{
	const TSharedRef<STextBlock> Line = SolidUiLook::Line(
		TEXT("Credits"),
		FLinearColor::White,
		SolidUiLook::TitleFont());
	TestEqual(TEXT("a line keeps its text"), Line->GetText().ToString(), FString(TEXT("Credits")));

	const TSharedRef<SWidget> Selected = SolidUiLook::SelectedLine(TEXT("1 Use portal"));
	TestTrue(TEXT("a selected line is a widget"), Selected->GetType() != NAME_None);
	const TSharedRef<SWidget> UnselectedLine = SolidUiLook::UnselectedLine(TEXT("2 Journal"), FLinearColor::White);
	TestEqual(TEXT("an unselected line keeps the selected line's type"), UnselectedLine->GetType(), Selected->GetType());

	const TSharedRef<SButton> Button = SolidUiLook::SelectedButton(
		TEXT("Close"),
		FOnClicked::CreateLambda([]()
		{
			return FReply::Handled();
		}));
	TestTrue(TEXT("a selected button is a widget"), Button->GetChildren() != nullptr);

	const TSharedRef<SButton> Unselected = SolidUiLook::UnselectedButton(
		TEXT("Cancel"),
		FOnClicked::CreateLambda([]()
		{
			return FReply::Handled();
		}));
	TestTrue(TEXT("an unselected button takes a click"), Unselected->IsEnabled());

	const TSharedRef<SButton> Disabled = SolidUiLook::DisabledButton(TEXT("Build squad"));
	TestFalse(TEXT("a disabled button does not take a click"), Disabled->IsEnabled());

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	const TSharedRef<SWidget> Panel = SolidUiLook::MenuPanel(Body);
	TestTrue(TEXT("the menu panel is a widget"), Panel->GetType() != NAME_None);
	TestFalse(TEXT("an empty widget misses the point"), SolidUiLook::Contains(nullptr, 0.f, 0.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
