#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidHUD.h"
#include "SolidMainMenu.h"
#include "SolidGameState.h"
#include "UI/SolidUiManager.h"
#include "Menus/SolidDebugShot.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidMainMenuEntriesTest,
	"SolidCore1.MainMenu.Entries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidMainMenuEntriesTest::RunTest(const FString& Parameters)
{
	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	TestTrue(TEXT("menu lists rows"), Entries.Num() >= 1);
	TestEqual(TEXT("entry count"), Entries.Num(), SolidMainMenu::EntryCount());

	TestEqual(TEXT("first is Use portal"), Entries[0].Label, FString(TEXT("Use portal")));
	TestEqual(
		TEXT("first item"),
		static_cast<uint8>(Entries[0].Item),
		static_cast<uint8>(ESolidMainMenuItem::UsePortal));
	TestEqual(
		TEXT("portal action"),
		static_cast<uint8>(SolidMainMenu::ActionForItem(Entries[0].Item)),
		static_cast<uint8>(ESolidMainMenuAction::OpenPortal));

	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		FSolidMainMenuEntry Found;
		TestTrue(TEXT("find row"), SolidMainMenu::FindEntry(Index, Found));
		TestEqual(TEXT("found label"), Found.Label, Entries[Index].Label);
		TestEqual(
			TEXT("found item"),
			static_cast<uint8>(Found.Item),
			static_cast<uint8>(Entries[Index].Item));
	}

	FSolidMainMenuEntry Missing;
	TestFalse(TEXT("no entry past the end"), SolidMainMenu::FindEntry(SolidMainMenu::EntryCount(), Missing));

	FSolidMainMenu Menu;
	TestFalse(TEXT("the menu starts closed"), Menu.IsOpen());
	TestTrue(TEXT("the menu builds its widget"), Menu.GetWidget().IsValid());
	TestFalse(TEXT("a menu row is a line, not a button"), Menu.ClickButton(TEXT("1 Use portal")));
	TestTrue(TEXT("choosing the current row marks it"), Menu.ChooseCurrent());
	TestTrue(TEXT("that choice is taken"), Menu.TakeChosenRow());
	if (Entries.Num() > 1)
	{
		Menu.SetIndex(1);
		TestTrue(TEXT("the new current row can be chosen"), Menu.ChooseCurrent());
		TestTrue(TEXT("that choice is taken"), Menu.TakeChosenRow());
	}
	TestFalse(TEXT("a point off the rows selects nothing"), Menu.SelectAt(-1.f, -1.f));
	TestEqual(TEXT("that miss leaves the index"), Menu.GetIndex(), Entries.Num() > 1 ? 1 : 0);

	USolidGameState* State = NewObject<USolidGameState>();
	TestNotNull(TEXT("state"), State);
	State->MaxSquadSize = 1;
	State->bAutoPlayDim = true;
	Menu.SetAvailability(State->MaxSquadSize, State);
	int32 SquadRow = INDEX_NONE;
	int32 PlayRow = INDEX_NONE;
	for (int32 Row = 0; Row < Entries.Num(); ++Row)
	{
		if (Entries[Row].Item == ESolidMainMenuItem::BuildSquad)
		{
			SquadRow = Row;
		}
		if (Entries[Row].Item == ESolidMainMenuItem::AutoPlay)
		{
			PlayRow = Row;
		}
	}
	TestTrue(TEXT("the menu lists Build squad"), SquadRow != INDEX_NONE);
	Menu.SetIndex(SquadRow);
	TestFalse(TEXT("Build squad cannot be chosen yet"), Menu.ChooseCurrent());
	TestFalse(TEXT("that miss does not choose Build squad"), Menu.TakeChosenRow());
	if (PlayRow != INDEX_NONE)
	{
		Menu.SetIndex(PlayRow);
		TestFalse(TEXT("the dimmed autoplay row cannot be chosen"), Menu.ChooseCurrent());
		TestFalse(TEXT("that miss does not start the script"), Menu.TakeChosenRow());
	}
	Menu.SetIndex(0);
	TestTrue(TEXT("Use portal can still be chosen"), Menu.ChooseCurrent());
	TestTrue(TEXT("that choice still chooses Use portal"), Menu.TakeChosenRow());

	const int32 Count = SolidMainMenu::EntryCount();
	const int32 Last = Count - 1;
	TestEqual(TEXT("wrap down"), SolidMainMenu::WrapIndex(0, 1), Count > 1 ? 1 : 0);
	TestEqual(TEXT("wrap past end"), SolidMainMenu::WrapIndex(Last, 1), 0);
	TestEqual(TEXT("wrap up"), SolidMainMenu::WrapIndex(0, -1), Last);
	if (Count > 2)
	{
		TestEqual(TEXT("wrap follows the list"), SolidMainMenu::WrapIndex(1, 1), 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidMainMenuHudTest,
	"SolidCore1.MainMenu.Hud",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidMainMenuHudTest::RunTest(const FString& Parameters)
{
	USolidUiManager* HostObject = NewObject<USolidUiManager>();
	UTEST_NOT_NULL(TEXT("ui manager"), HostObject);
	USolidUiManager& Host = *HostObject;
	TestFalse(TEXT("menu closed"), Host.GetMainMenu().IsOpen());
	TestEqual(TEXT("selection starts at Use portal"), Host.GetMainMenu().GetIndex(), 0);

	Host.GetMainMenu().SetIndex(0);
	Host.PerformUiAction(ESolidUiAction::ShowMainMenu);
	TestTrue(TEXT("the host shows the menu"), Host.IsOverlaid());
	TestTrue(TEXT("the shown panel is the menu the host owns"), Host.GetPanel() == &Host.GetMainMenu());
	TestTrue(TEXT("showing opens the menu"), Host.GetMainMenu().IsOpen());
	TestFalse(TEXT("confirm without a game leaves the menu up"), Host.GetMainMenu().Confirm(nullptr).bHideSelf);

	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	for (int32 Index = 1; Index < Entries.Num(); ++Index)
	{
		Host.GetMainMenu().Move(1);
		TestEqual(TEXT("down follows the list"), Host.GetMainMenu().GetIndex(), Index);
	}
	Host.GetMainMenu().Move(1);
	TestEqual(TEXT("down wraps to Use portal"), Host.GetMainMenu().GetIndex(), 0);
	Host.GetMainMenu().Move(-1);
	TestEqual(TEXT("up wraps to the last row"), Host.GetMainMenu().GetIndex(), Entries.Num() - 1);

	Host.GetMainMenu().SetIndex(0);
	TestEqual(TEXT("number key selects Use portal"), Host.GetMainMenu().GetIndex(), 0);
	if (Entries.Num() > 1)
	{
		Host.GetMainMenu().SetIndex(1);
		TestEqual(TEXT("number key selects the next row"), Host.GetMainMenu().GetIndex(), 1);
	}
	Host.GetMainMenu().SetIndex(99);
	TestEqual(TEXT("index clamps"), Host.GetMainMenu().GetIndex(), Entries.Num() - 1);

	Host.Hide();
	TestFalse(TEXT("hiding closes the menu"), Host.GetMainMenu().IsOpen());

	Host.GetJournal().LoadRows(nullptr);
	Host.PerformUiAction(ESolidUiAction::ShowJournal);
	TestTrue(TEXT("journal opens"), Host.GetJournal().IsOpen());
	TestTrue(TEXT("the journal is an overlay"), Host.IsOverlaid());
	Host.Hide();
	TestFalse(TEXT("hiding closes the journal"), Host.GetJournal().IsOpen());

	Host.PerformUiAction(ESolidUiAction::ShowSquad);
	TestTrue(TEXT("squad builder opens"), Host.GetSquadBuilder().IsOpen());
	TestTrue(TEXT("the shown panel is the squad builder"), Host.GetPanel() == &Host.GetSquadBuilder());
	Host.Confirm();
	TestFalse(TEXT("Enter confirms the squad builder"), Host.GetSquadBuilder().IsOpen());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidMainMenuOrderTest,
	"SolidCore1.MainMenu.Order",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidMainMenuOrderTest::RunTest(const FString& Parameters)
{
	const TCHAR* Labels[] = {
		TEXT("Use portal"),
		TEXT("Journal"),
		TEXT("Build squad"),
		TEXT("Character editor"),
		TEXT("Credits"),
		TEXT("Exit Game"),
	};
	const ESolidMainMenuItem Items[] = {
		ESolidMainMenuItem::UsePortal,
		ESolidMainMenuItem::Journal,
		ESolidMainMenuItem::BuildSquad,
		ESolidMainMenuItem::CharacterEditor,
		ESolidMainMenuItem::Credits,
		ESolidMainMenuItem::ExitGame,
	};
	const ESolidMainMenuAction Actions[] = {
		ESolidMainMenuAction::OpenPortal,
		ESolidMainMenuAction::ShowJournal,
		ESolidMainMenuAction::OpenSquad,
		ESolidMainMenuAction::OpenCharacterEditor,
		ESolidMainMenuAction::ShowCredits,
		ESolidMainMenuAction::Quit,
	};

	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	TestTrue(TEXT("menu has the known rows"), Entries.Num() >= UE_ARRAY_COUNT(Labels));
	if (Entries.Num() < UE_ARRAY_COUNT(Labels))
	{
		return false;
	}

	int32 Cursor = 0;
	for (int32 Expected = 0; Expected < UE_ARRAY_COUNT(Labels); ++Expected)
	{
		bool bFound = false;
		for (; Cursor < Entries.Num(); ++Cursor)
		{
			if (Entries[Cursor].Label != Labels[Expected])
			{
				continue;
			}
			TestEqual(
				TEXT("row item"),
				static_cast<uint8>(Entries[Cursor].Item),
				static_cast<uint8>(Items[Expected]));
			TestEqual(
				TEXT("row action"),
				static_cast<uint8>(SolidMainMenu::ActionForItem(Entries[Cursor].Item)),
				static_cast<uint8>(Actions[Expected]));
			bFound = true;
			++Cursor;
			break;
		}
		TestTrue(TEXT("known row stays in order"), bFound);
	}

	TestEqual(TEXT("Exit Game is last"), Entries.Last().Label, FString(TEXT("Exit Game")));
	FSolidMainMenuEntry PastEnd;
	TestFalse(TEXT("no row past the end"), SolidMainMenu::FindEntry(SolidMainMenu::EntryCount(), PastEnd));
	TestFalse(TEXT("key 9 has no row"), SolidMainMenu::FindEntry(8, PastEnd));

	int32 QuitRows = 0;
	for (const FSolidMainMenuEntry& Entry : Entries)
	{
		if (SolidMainMenu::ActionForItem(Entry.Item) == ESolidMainMenuAction::Quit)
		{
			++QuitRows;
			TestEqual(TEXT("quit row is Exit Game"), Entry.Label, FString(TEXT("Exit Game")));
		}
		TestFalse(TEXT("no Test Drill row"), Entry.Label == TEXT("Test Drill"));
		TestFalse(TEXT("no Inventory row"), Entry.Label == TEXT("Inventory"));
		TestFalse(TEXT("no Enter cave row"), Entry.Label == TEXT("Enter cave"));
		TestFalse(TEXT("no Leave cave row"), Entry.Label == TEXT("Leave cave"));
	}
	TestEqual(TEXT("only Exit Game quits"), QuitRows, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidMainMenuCaveRowTest,
	"SolidCore1.MainMenu.Cave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidMainMenuCaveRowTest::RunTest(const FString& Parameters)
{
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidMainMenuControllerKeyTest,
	"SolidCore1.MainMenu.Controller",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidMainMenuControllerKeyTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("menu button opens the menu"), SolidMainMenu::ControllerKey() == EKeys::Gamepad_Special_Right);
	TestFalse(TEXT("view stays inventory"), SolidMainMenu::ControllerKey() == EKeys::Gamepad_Special_Left);
	TestFalse(TEXT("A stays jump"), SolidMainMenu::ControllerKey() == EKeys::Gamepad_FaceButton_Bottom);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidDebugShotRecipeTest,
	"SolidCore1.MainMenu.DebugShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidDebugShotRecipeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("the row is Debug Shot"), FString(SolidDebugShot::Label()), FString(TEXT("Debug Shot")));
	TestEqual(TEXT("the town is Dragongate"), SolidDebugShot::TownId, SolidTowns::Dragongate);
	TestEqual(TEXT("ten metres south"), SolidDebugShot::SouthOfMarkCm, 1000.f);
	TestEqual(TEXT("four companions stand in the parade"), static_cast<int32>(UE_ARRAY_COUNT(SolidDebugShot::Wear)), 4);
	TestEqual(TEXT("Sam is first"), FString(SolidDebugShot::Wear[0].Name), FString(TEXT("Sam")));
	for (const SolidDebugShot::FWear& Wear : SolidDebugShot::Wear)
	{
		TestEqual(TEXT("shirt specular is zero"), Wear.Shirt.Specular, 0.f);
		TestEqual(TEXT("trouser specular is zero"), Wear.Trousers.Specular, 0.f);
		TestEqual(TEXT("shirt metallic is zero"), Wear.Shirt.Metallic, 0.f);
		TestEqual(TEXT("trouser metallic is zero"), Wear.Trousers.Metallic, 0.f);
		TestFalse(TEXT("shirt stays lit"), Wear.Shirt.bUnlit);
		TestFalse(TEXT("trousers stay lit"), Wear.Trousers.bUnlit);
		TestFalse(TEXT("shirt is not the flat colour"), Wear.Shirt.bFlat);
		TestFalse(TEXT("trousers are not the flat colour"), Wear.Trousers.bFlat);
	}
	TestEqual(TEXT("Morgan is third"), FString(SolidDebugShot::Wear[2].Name), FString(TEXT("Morgan")));
	TestEqual(TEXT("Quinn is last"), FString(SolidDebugShot::Wear[3].Name), FString(TEXT("Quinn")));
	TestEqual(TEXT("the formation is Parade"), FString(SolidDebugShot::FormationName), FString(TEXT("Parade")));
	TestEqual(TEXT("the sight is True"), static_cast<uint8>(SolidDebugShot::Sight), static_cast<uint8>(ESolidSight::True));
	TestEqual(TEXT("facing south"), SolidDebugShot::FacingYawDeg, SolidTowns::SignFacesSouthYawDeg);
	TestEqual(TEXT("the shot waits four seconds"), SolidDebugShot::CaptureDelaySeconds, 4.f);
	TestTrue(TEXT("-DebugShot requests a launch"), SolidDebugShot::RequestsLaunch(TEXT("-DebugShot")));
	TestTrue(TEXT("the switch can sit among other arguments"), SolidDebugShot::RequestsLaunch(TEXT("-log -DebugShot")));
	TestFalse(TEXT("an ordinary launch does not take the shot"), SolidDebugShot::RequestsLaunch(TEXT("-log")));
	TestFalse(TEXT("a missing command line does not take the shot"), SolidDebugShot::RequestsLaunch(nullptr));

	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	for (const FSolidMainMenuEntry& Entry : Entries)
	{
		TestFalse(TEXT("Debug Shot stays off the menu"), Entry.Item == ESolidMainMenuItem::DebugShot);
		TestFalse(TEXT("the menu does not read Debug Shot"), Entry.Label == TEXT("Debug Shot"));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
