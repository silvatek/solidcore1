#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "SolidCredits.h"
#include "SolidFurnishings.h"
#include "SolidUiManager.h"
#include "SolidUiPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidUiManagerTest,
	"SolidCore1.UI.Manager",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidUiManagerTest::RunTest(const FString& Parameters)
{
	USolidUiManager* ManagerObject = NewObject<USolidUiManager>();
	UTEST_NOT_NULL(TEXT("ui manager"), ManagerObject);
	USolidUiManager& Manager = *ManagerObject;
	TestFalse(TEXT("the manager starts with no panel"), Manager.IsOverlaid());
	TestFalse(TEXT("an empty manager does not freeze the camera"), Manager.FreezesCamera());
	TestNull(TEXT("an empty manager has no panel"), Manager.GetPanel());
	TestFalse(TEXT("the manager owns closed credits"), Manager.GetCredits().IsOpen());
	TestTrue(TEXT("credits is an overlay"), Manager.GetCredits().IsOverlay());
	TestFalse(TEXT("the manager owns closed furnishings"), Manager.GetFurnishings().IsOpen());
	TestFalse(TEXT("furnishings is not an overlay"), Manager.GetFurnishings().IsOverlay());
	TestEqual(TEXT("wheel up is one facing, the same way as Q"), FSolidFurnishings::WheelSteps(1.f), 1);
	TestEqual(TEXT("wheel down is the other way, the same as E"), FSolidFurnishings::WheelSteps(-1.f), -1);
	TestEqual(TEXT("a quiet wheel does not turn"), FSolidFurnishings::WheelSteps(0.f), 0);
	TestEqual(TEXT("a wheel spike stays within three facings"), FSolidFurnishings::WheelSteps(4.f), 3);
	FSolidMouseInfo ClosedClick;
	TestFalse(
		TEXT("closed furnishings leave a world click"),
		Manager.GetFurnishings().HandleWorldClick(ClosedClick, nullptr));
	TestFalse(
		TEXT("credits leave a world click"),
		Manager.GetCredits().HandleWorldClick(ClosedClick, nullptr));
	TestFalse(TEXT("furnishings starts with nothing held"), Manager.GetFurnishings().IsHoldingFurnishing());
	TestTrue(TEXT("furnishings starts with no held name"), FString(Manager.GetFurnishings().HeldFurnishingName()).IsEmpty());
	TestEqual(TEXT("furnishings starts on the first catalogue row"), Manager.GetFurnishings().FurnishingBrowserHighlight(), 0);
	TestTrue(TEXT("furnishings starts with no hover name"), FString(Manager.GetFurnishings().ArrangeHoverName()).IsEmpty());
	TestNull(TEXT("furnishings starts with no arrange interior"), Manager.GetFurnishings().ArrangeInterior());
	Manager.GetFurnishings().ApplyArrangeActors();
	TestNull(TEXT("applying with no floor leaves the interior empty"), Manager.GetFurnishings().ArrangeInterior());
	int32 PieceX = 0;
	int32 PieceY = 0;
	TestFalse(
		TEXT("a ray with no floor finds no furnishing"),
		Manager.GetFurnishings().FurnishingInFront(FVector::ZeroVector, FVector::ForwardVector, 0.f, false, PieceX, PieceY));
	TestTrue(TEXT("furnishings builds its widget"), Manager.GetFurnishings().GetWidget().IsValid());
	TestTrue(TEXT("furnishings has a Close button"), Manager.GetFurnishings().ClickButton(TEXT("Close")));
	TestEqual(
		TEXT("furnishings starts with nothing selected"),
		Manager.GetFurnishings().SelectedItemLabel(),
		FString(TEXT("Nothing selected")));
	Manager.PerformUiAction(ESolidUiAction::ShowFurnishing);
	Manager.GetFurnishings().SetIndex(1);
	TestTrue(TEXT("the manager shows furnishings"), Manager.GetFurnishings().IsOpen());
	TestTrue(TEXT("the shown panel is furnishings"), Manager.GetPanel() == &Manager.GetFurnishings());
	TestEqual(TEXT("the shown furnishings keep the highlight"), Manager.GetFurnishings().GetIndex(), 1);
	TestFalse(TEXT("shown furnishings are not an overlay"), Manager.IsOverlaid());
	Manager.WheelFromInput(0.f);
	TestTrue(TEXT("a quiet wheel leaves furnishings open"), Manager.GetFurnishings().IsOpen());
	TestFalse(TEXT("a miss leaves the furnishing highlight"), Manager.SelectAt(-1.f, -1.f));
	UWorld* FurnishingsWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SolidFurnishingsRefreshWorld"));
	UTEST_NOT_NULL(TEXT("furnishings refresh world"), FurnishingsWorld);
	Manager.GetFurnishings().SetIndex(0);
	TestFalse(
		TEXT("a quiet furnishings refresh leaves the rows"),
		Manager.GetFurnishings().Refresh(FurnishingsWorld));
	TestEqual(
		TEXT("a quiet furnishings refresh keeps the catalogue highlight"),
		Manager.GetFurnishings().GetIndex(),
		0);
	FurnishingsWorld->DestroyWorld(false);
	Manager.Hide();
	TestFalse(TEXT("hiding furnishings closes it"), Manager.GetFurnishings().IsOpen());
	Manager.Hide();
	TestFalse(TEXT("hiding an empty manager leaves it empty"), Manager.IsOverlaid());

	Manager.PerformUiAction(ESolidUiAction::ShowCredits);
	TestTrue(TEXT("the manager shows the credits panel"), Manager.IsOverlaid());
	TestFalse(TEXT("credits does not freeze the camera"), Manager.FreezesCamera());
	TestTrue(TEXT("the shown panel is the credits the manager owns"), Manager.GetPanel() == &Manager.GetCredits());
	TestTrue(TEXT("showing opens the panel"), Manager.GetCredits().IsOpen());
	TestTrue(TEXT("credits has a widget for the manager"), Manager.GetCredits().GetWidget().IsValid());

	Manager.Hide();
	TestFalse(TEXT("hiding clears the manager"), Manager.IsOverlaid());
	TestFalse(TEXT("hiding closes the panel"), Manager.GetCredits().IsOpen());

	Manager.PerformUiAction(ESolidUiAction::ShowCredits);
	TestFalse(TEXT("a miss leaves the panel up"), Manager.CloseAt(-1.f, -1.f));
	TestTrue(TEXT("the manager still shows credits after a miss"), Manager.IsOverlaid());
	Manager.Hide();

	Manager.PerformUiAction(ESolidUiAction::ShowCredits);
	TestTrue(TEXT("that action shows credits"), Manager.IsOverlaid());
	TestTrue(TEXT("the shown panel is credits"), Manager.GetPanel() == &Manager.GetCredits());
	Manager.Hide();
	Manager.GetJournal().LoadRows(nullptr);
	Manager.PerformUiAction(ESolidUiAction::ShowJournal);
	TestTrue(TEXT("that action shows the journal"), Manager.IsOverlaid());
	TestTrue(TEXT("the shown panel is the journal"), Manager.GetPanel() == &Manager.GetJournal());
	TestTrue(TEXT("the journal builds its widget"), Manager.GetJournal().GetWidget().IsValid());
	TestTrue(TEXT("Close is on the journal"), Manager.GetJournal().ClickButton(FSolidJournal::CloseLabel));
	TestFalse(TEXT("Close takes the journal down"), Manager.GetJournal().IsOpen());
	Manager.GetJournal().LoadRows(nullptr);
	Manager.PerformUiAction(ESolidUiAction::ShowJournal);
	TestFalse(TEXT("refresh leaves unchanged journal rows"), Manager.GetJournal().RefreshRows(nullptr));
	TestTrue(TEXT("refresh leaves the open journal up"), Manager.GetJournal().IsOpen());
	Manager.Hide();
	TestFalse(TEXT("hiding closes the journal"), Manager.GetJournal().IsOpen());
	TestFalse(TEXT("refresh leaves a closed journal closed"), Manager.GetJournal().RefreshRows(nullptr));
	TestFalse(TEXT("a closed journal stays closed"), Manager.GetJournal().IsOpen());

	TestFalse(TEXT("the manager owns a closed company choice"), Manager.GetCompanySelect().IsOpen());
	Manager.GetCompanySelect().LoadRows(nullptr);
	Manager.PerformUiAction(ESolidUiAction::ShowCompanySelect);
	TestTrue(TEXT("the manager shows the company choice"), Manager.IsOverlaid());
	TestTrue(TEXT("the shown panel is the company choice"), Manager.GetPanel() == &Manager.GetCompanySelect());
	TestTrue(TEXT("the company choice builds its widget"), Manager.GetCompanySelect().GetWidget().IsValid());
	TestFalse(TEXT("a miss leaves the company choice"), Manager.SelectAt(-1.f, -1.f));
	TestFalse(TEXT("refresh leaves an unchanged company list"), Manager.GetCompanySelect().RefreshRows(nullptr));
	TestTrue(TEXT("refresh leaves the open company choice up"), Manager.GetCompanySelect().IsOpen());
	Manager.Hide();
	TestFalse(TEXT("hiding closes the company choice"), Manager.GetCompanySelect().IsOpen());
	TestFalse(TEXT("refresh leaves a closed company choice closed"), Manager.GetCompanySelect().RefreshRows(nullptr));
	TestFalse(TEXT("a closed company choice stays closed"), Manager.GetCompanySelect().IsOpen());
	Manager.GetCompanySelect().LoadRows(nullptr);
	Manager.PerformUiAction(ESolidUiAction::ShowCompanySelect);
	TestFalse(TEXT("confirm waits for a focused button"), Manager.GetCompanySelect().Confirm(nullptr).bHideSelf);
	TestTrue(TEXT("company choice takes Left and Right"), Manager.MoveGroup(1));
	TestTrue(TEXT("Right moves company choice to the buttons"), Manager.GetCompanySelect().IsButtonFocused());
	TestFalse(TEXT("a miss leaves the company choice unchosen"), Manager.GetCompanySelect().TakeChosen());
	TestFalse(TEXT("a miss selects no company button"), Manager.SelectAt(-1.f, -1.f));
	TestTrue(TEXT("a company click stays on the page"), Manager.GetCompanySelect().IsOpen());
	Manager.Hide();
	TestFalse(TEXT("hiding takes company choice down when the game is not choosing"), Manager.GetCompanySelect().IsOpen());

	Manager.ToggleMainMenu();
	TestTrue(TEXT("F10 opens the main menu"), Manager.GetMainMenu().IsOpen());
	TestTrue(TEXT("the shown panel is the main menu"), Manager.GetPanel() == &Manager.GetMainMenu());
	Manager.ToggleMainMenu();
	TestTrue(TEXT("F10 leaves an open overlay up"), Manager.GetMainMenu().IsOpen());
	Manager.CloseFromInput();
	TestFalse(TEXT("Escape closes the main menu"), Manager.GetMainMenu().IsOpen());
	Manager.ToggleInventory();
	TestTrue(TEXT("Slash opens the inventory"), Manager.GetInventory().IsOpen());
	Manager.ToggleInventory();
	TestFalse(TEXT("Slash closes the inventory"), Manager.GetInventory().IsOpen());
	Manager.Hide();
	TestFalse(TEXT("hiding closes the main menu"), Manager.GetMainMenu().IsOpen());

	Manager.GetMainMenu().SetIndex(0);
	Manager.PerformUiAction(ESolidUiAction::ShowMainMenu);
	TestTrue(TEXT("the manager selects a menu option by its text"), Manager.SelectOptionWithText(TEXT("Journal")));
	TestEqual(TEXT("that text selects the journal row"), Manager.GetMainMenu().GetIndex(), 1);
	TestFalse(TEXT("missing text selects nothing"), Manager.SelectOptionWithText(TEXT("Missing")));
	TestTrue(TEXT("an overlay takes Up and Down"), Manager.Move(1));
	TestEqual(TEXT("that move selects the next menu row"), Manager.GetMainMenu().GetIndex(), 2);
	Manager.Hide();
	TestFalse(TEXT("a closed manager takes no move"), Manager.Move(1));

	Manager.GetConfirmation().Open(TEXT("Exit the game?"));
	Manager.PerformUiAction(ESolidUiAction::ShowConfirmation);
	TestTrue(TEXT("the manager shows the confirmation panel"), Manager.IsOverlaid());
	TestTrue(TEXT("the shown panel is the confirmation the manager owns"), Manager.GetPanel() == &Manager.GetConfirmation());
	TestEqual(TEXT("the confirmation keeps its message"), Manager.GetConfirmation().GetMessage(), FString(TEXT("Exit the game?")));
	TestTrue(TEXT("OK is the selected button"), Manager.GetConfirmation().ClickButton(TEXT("OK")));
	Manager.Hide();
	TestFalse(TEXT("hiding closes the confirmation"), Manager.GetConfirmation().IsOpen());

	TestFalse(TEXT("the manager owns a closed squad builder"), Manager.GetSquadBuilder().IsOpen());
	TestFalse(TEXT("the manager owns a closed stronghold name page"), Manager.GetStrongholdName().IsOpen());
	TestFalse(TEXT("the manager owns a closed stronghold site page"), Manager.GetStrongholdSite().IsOpen());
	TestFalse(TEXT("the manager owns a closed inventory"), Manager.GetInventory().IsOpen());
	Manager.PerformUiAction(ESolidUiAction::ShowInventory);
	TestTrue(TEXT("the manager shows the inventory"), Manager.IsOverlaid());
	TestTrue(TEXT("the shown panel is the inventory"), Manager.GetPanel() == &Manager.GetInventory());
	Manager.Hide();
	TestFalse(TEXT("hiding closes the inventory"), Manager.GetInventory().IsOpen());

	Manager.PerformUiAction(ESolidUiAction::ShowMainMenu);
	TestFalse(TEXT("the main menu does not freeze the camera"), Manager.FreezesCamera());
	Manager.Hide();
	Manager.PerformUiAction(ESolidUiAction::ShowCharacterEditor);
	TestTrue(TEXT("the character editor freezes the camera"), Manager.FreezesCamera());
	Manager.Hide();
	TestFalse(TEXT("hiding the character editor unfreezes the camera"), Manager.FreezesCamera());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
