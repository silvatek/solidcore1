#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Events/SolidMessages.h"
#include "Journal/SolidJournal.h"
#include "Lairs/SolidLair.h"
#include "SolidGameState.h"
#include "Company/SolidCaptain.h"
#include "SolidPortal.h"
#include "SolidUiManager.h"
#include "Terrain/SolidWorldChart.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidPortalChoicesTest,
	"SolidCore1.Portal.Choices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidPortalChoicesTest::RunTest(const FString& Parameters)
{
	TArray<SolidPortal::FChoice> Choices;
	SolidPortal::CollectChoices(Choices);
	TestEqual(TEXT("one row per town"), Choices.Num(), SolidPortal::TownCount());
	TestTrue(TEXT("lists every town"), SolidPortal::TownCount() >= SolidTowns::DefinitionCount);
	if (Choices.Num() < SolidTowns::DefinitionCount)
	{
		return false;
	}

	for (int32 Index = 0; Index < SolidTowns::DefinitionCount; ++Index)
	{
		TestEqual(TEXT("town id"), Choices[Index].TownId, SolidTowns::Definitions[Index].Id);
		TestEqual(TEXT("town name"), Choices[Index].Name, FString(SolidTowns::Definitions[Index].Name));
	}

	SolidPortal::FChoice Found;
	TestTrue(TEXT("find Relion"), SolidPortal::FindChoice(1, Found));
	TestEqual(TEXT("found name"), Found.Name, FString(TEXT("Relion")));
	TestTrue(TEXT("find Dragongate"), SolidPortal::FindChoice(5, Found));
	TestEqual(TEXT("Dragongate is town 5"), Found.TownId, 5);
	const SolidTowns::FTownInfo* GateTown = SolidTowns::Find(Found.TownId);
	TestNotNull(TEXT("Dragongate info"), GateTown);
	if (GateTown)
	{
		TestEqual(
			TEXT("Dragongate is a wall gate"),
			static_cast<uint8>(GateTown->Type),
			static_cast<uint8>(SolidTowns::ETownType::WallGate));
	}
	TestTrue(TEXT("find Rathen"), SolidPortal::FindChoice(6, Found));
	TestEqual(TEXT("Rathen is town 6"), Found.TownId, 6);
	TestFalse(TEXT("past the list"), SolidPortal::FindChoice(SolidPortal::TownCount(), Found));

	TestEqual(TEXT("wrap down"), SolidPortal::WrapIndex(0, 1), 1);
	TestEqual(TEXT("wrap past end"), SolidPortal::WrapIndex(SolidPortal::TownCount() - 1, 1), 0);
	TestEqual(TEXT("wrap up"), SolidPortal::WrapIndex(0, -1), SolidPortal::TownCount() - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidPortalLandingTest,
	"SolidCore1.Portal.Landing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidPortalLandingTest::RunTest(const FString& Parameters)
{
	TArray<FIntPoint> Cells;
	Cells.Add(FIntPoint(10, 5));
	Cells.Add(FIntPoint(3, 8));
	Cells.Add(FIntPoint(1, 5));
	FIntPoint Chosen = FIntPoint::ZeroValue;
	TestTrue(TEXT("picks a cell"), SolidPortal::ChooseLandingCell(Cells, Chosen));
	TestEqual(TEXT("northernmost row"), Chosen.Y, 5);
	TestEqual(TEXT("easternmost on that row"), Chosen.X, 10);

	TArray<FIntPoint> Empty;
	TestFalse(TEXT("no cells"), SolidPortal::ChooseLandingCell(Empty, Chosen));

	const FVector2D Plaza(0.f, -450.f);
	const FVector2D Center(1000.f, 2000.f);
	const FVector2D Landing = SolidPortal::LandingXY(Center, Plaza);
	TestTrue(TEXT("lands south of the cell center"), Landing.Equals(FVector2D(1000.f, 1550.f), 0.1f));

	const FVector Captain(10.f, 20.f, 300.f);
	const FVector Delta = SolidPortal::SquadDelta(Captain, Landing);
	TestTrue(TEXT("delta is planar"), FMath::IsNearlyZero(Delta.Z));
	TestTrue(TEXT("delta reaches the landing"), FVector2D(Captain.X + Delta.X, Captain.Y + Delta.Y).Equals(Landing, 0.1f));

	USolidWorldChart* Map = NewObject<USolidWorldChart>();
	TestTrue(TEXT("shipped map loads"), Map->LoadDefault());
	const float Half = 0.5f * 512.f * 200.f;
	const FVector2D GameMin(-Half, -Half);
	const FVector2D GameMax(Half, Half);
	for (const SolidTowns::FTownInfo& Town : SolidTowns::Definitions)
	{
		const int32 TownId = Town.Id;
		FSolidWorldChartMark Mark;
		if (!Map->FindTownMarker(TownId, Mark))
		{
			TestTrue(TEXT("only a wall gate may be missing from the map"),
				Town.Type == SolidTowns::ETownType::WallGate);
			continue;
		}

		FVector2D TownXY = FVector2D::ZeroVector;
		TestTrue(TEXT("the town mark projects"), Map->TerrainPointToWorld(Mark.TerrainPoint, GameMin, GameMax, TownXY));
		TestEqual(
			*FString::Printf(TEXT("town %d landing is that town"), TownId),
			Map->SampleLocationId(TownXY.X, TownXY.Y, GameMin, GameMax),
			TownId);
	}

	FSolidWorldChartMark Kanfold;
	TestTrue(TEXT("Kanfold"), Map->FindTownMarker(SolidTowns::Kanfold, Kanfold));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidPortalManagerTest,
	"SolidCore1.Portal.Manager",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidPortalManagerTest::RunTest(const FString& Parameters)
{
	USolidUiManager* ManagerObject = NewObject<USolidUiManager>();
	UTEST_NOT_NULL(TEXT("ui manager"), ManagerObject);
	USolidUiManager& Manager = *ManagerObject;
	TestFalse(TEXT("portal closed"), Manager.GetPortal().IsOpen());

	Manager.GetPortal().SetIndex(0);
	Manager.PerformUiAction(ESolidUiAction::OpenPortal);
	TestTrue(TEXT("the manager shows the portal"), Manager.IsOverlaid());
	TestTrue(TEXT("portal opens"), Manager.GetPortal().IsOpen());
	TestTrue(TEXT("the shown panel is the portal the manager owns"), Manager.GetPanel() == &Manager.GetPortal());
	TestEqual(TEXT("first town"), Manager.GetPortal().GetIndex(), 0);

	Manager.GetPortal().Move(1);
	TestEqual(TEXT("down selects the next town"), Manager.GetPortal().GetIndex(), 1);
	Manager.GetPortal().Move(-1);
	Manager.GetPortal().Move(-1);
	TestEqual(TEXT("up wraps to the last town"), Manager.GetPortal().GetIndex(), SolidPortal::TownCount() - 1);

	Manager.GetPortal().SetIndex(99);
	TestEqual(TEXT("index clamps"), Manager.GetPortal().GetIndex(), SolidPortal::TownCount() - 1);

	Manager.GetPortal().SetIndex(0);
	Manager.PerformUiAction(ESolidUiAction::OpenPortal);
	TestTrue(TEXT("that action shows the portal"), Manager.GetPortal().IsOpen());
	TestEqual(TEXT("that action starts at the first town"), Manager.GetPortal().GetIndex(), 0);
	TestFalse(TEXT("confirm with no world leaves the portal up"), Manager.GetPortal().Confirm(nullptr).bHideSelf);
	TestTrue(TEXT("that miss leaves the portal open"), Manager.GetPortal().IsOpen());

	Manager.Hide();
	TestFalse(TEXT("hiding closes the portal"), Manager.GetPortal().IsOpen());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidPortalPanelTest,
	"SolidCore1.Portal.Panel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidPortalPanelTest::RunTest(const FString& Parameters)
{
	FSolidPortal Portal;
	TestFalse(TEXT("portal panel starts closed"), Portal.IsOpen());
	Portal.Open();
	TestTrue(TEXT("portal panel opens"), Portal.IsOpen());
	TestEqual(TEXT("first town"), Portal.GetIndex(), 0);
	TestTrue(TEXT("the portal builds its list"), Portal.GetWidget().IsValid());

	Portal.Move(1);
	TestEqual(TEXT("down selects the next town"), Portal.GetIndex(), 1);
	Portal.Move(-1);
	Portal.Move(-1);
	TestEqual(TEXT("up wraps to the last town"), Portal.GetIndex(), SolidPortal::TownCount() - 1);

	Portal.SetIndex(99);
	TestEqual(TEXT("index clamps"), Portal.GetIndex(), SolidPortal::TownCount() - 1);

	Portal.SetIndex(0);
	TestTrue(TEXT("the current place can be chosen"), Portal.ChooseCurrent());
	TestTrue(TEXT("that choice is taken"), Portal.TakeChosenRow());
	TestFalse(TEXT("a point off the rows selects nothing"), Portal.SelectAt(-1.f, -1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidPortalTunnelMouthTest,
	"SolidCore1.Portal.TunnelMouth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidPortalTunnelMouthTest::RunTest(const FString& Parameters)
{
	TArray<SolidPortal::FChoice> Choices;
	SolidPortal::CollectChoices(Choices);
	TestEqual(
		TEXT("tunnels follow the towns"),
		Choices.Num(),
		SolidTowns::DefinitionCount + SolidPortal::ExtraPlaceCount);
	const int32 TunnelIndex = SolidTowns::DefinitionCount;
	if (!TestTrue(TEXT("the tunnels row is on the list"), Choices.IsValidIndex(TunnelIndex)))
	{
		return false;
	}

	const SolidPortal::FChoice& Tunnels = Choices[TunnelIndex];
	TestEqual(TEXT("tunnels name"), Tunnels.Name, FString(SolidLair::IglinTunnels.Name));
	TestEqual(
		TEXT("tunnels place"),
		static_cast<uint8>(Tunnels.Place),
		static_cast<uint8>(SolidPortal::EPlace::TunnelMouth));
	TestEqual(TEXT("tunnels end is the Iglin Tunnels Entrance"), static_cast<int32>(Tunnels.TunnelEnd), static_cast<int32>(SolidLair::Entrance));
	TestEqual(TEXT("tunnels are not a town"), Tunnels.TownId, INDEX_NONE);

	SolidPortal::FChoice Found;
	TestTrue(TEXT("find the tunnels"), SolidPortal::FindChoice(TunnelIndex, Found));
	TestEqual(TEXT("found tunnels"), Found.Name, FString(SolidLair::IglinTunnels.Name));

	USolidWorldChart* Map = NewObject<USolidWorldChart>();
	TestTrue(TEXT("shipped map loads"), Map->LoadDefault());
	const float Half = 0.5f * 512.f * 200.f;
	const FVector2D GameMin(-Half, -Half);
	const FVector2D GameMax(Half, Half);
	TArray<SolidLair::FEntrance> Mouths;
	TestTrue(TEXT("the Iglin Tunnels Entrance is on the map"), SolidLair::CollectEntrances(Map, GameMin, GameMax, Mouths) >= 1);
	const SolidLair::FEntrance* Mouth = nullptr;
	for (const SolidLair::FEntrance& Entrance : Mouths)
	{
		if (Entrance.EndMarker == SolidLair::Entrance)
		{
			Mouth = &Entrance;
			break;
		}
	}
	if (!TestNotNull(TEXT("X entrance"), Mouth))
	{
		return false;
	}

	const FVector2D Landing = SolidPortal::NorthOfEntrance(Mouth->WorldXY);
	TestTrue(TEXT("landing keeps the mouth's easting"), FMath::IsNearlyEqual(Landing.X, Mouth->WorldXY.X, 0.1f));
	TestTrue(
		TEXT("landing is north of the mouth"),
		FMath::IsNearlyEqual(Landing.Y - Mouth->WorldXY.Y, SolidPortal::NorthOfEntranceCm, 0.1f));
	TestTrue(TEXT("the mouth faces north"), FMath::IsNearlyEqual(Mouth->FacingYawDeg, 90.f, 0.1f));
	TestTrue(
		TEXT("the captain faces the mouth"),
		FMath::IsNearlyEqual(SolidPortal::YawTowardMouth(Mouth->FacingYawDeg), -90.f, 0.1f));

	FVector2D GrassXY = FVector2D::ZeroVector;
	FVector2D MarkerXY = FVector2D::ZeroVector;
	TestTrue(TEXT("grass point projects"), Map->TerrainPointToWorld(Mouth->GrassPoint, GameMin, GameMax, GrassXY));
	TestTrue(TEXT("marker point projects"), Map->TerrainPointToWorld(Mouth->TerrainPoint, GameMin, GameMax, MarkerXY));
	TestTrue(TEXT("landing is north of the grass point"), Landing.Y > GrassXY.Y);
	TestTrue(TEXT("landing is north of the marker"), Landing.Y > MarkerXY.Y);
	TestEqual(
		TEXT("landing is not a town"),
		Map->SampleLocationId(Landing.X, Landing.Y, GameMin, GameMax),
		INDEX_NONE);

	USolidGameState& State = *NewObject<USolidGameState>();
	USolidCaptain& StateCaptain = *NewObject<USolidCaptain>();
	const int32 KilledIndex = SolidEvents::FindIndexById(SolidEvents::IdKilledByMonsters);
	const SolidEvents::FResult Recorded = SolidEvents::MarkComplete(State, StateCaptain, SolidEvents::IdDrivenFromVillage);
	TestTrue(TEXT("the portal records Driven from the village"), Recorded.bFired);
	TestTrue(TEXT("the tunnels open"), SolidLair::TunnelsOpen(State));
	TestFalse(TEXT("the cave stays shut"), State.bStrongholdsEnabled);
	TestTrue(TEXT("killed by monsters is still unfired"), KilledIndex != INDEX_NONE && !State.bFired[KilledIndex]);
	TestTrue(TEXT("the title is set"), Recorded.bSetTitle);
	TestEqual(TEXT("title is Outcast"), FString(CaptainTitleName(StateCaptain.Title)), FString(CaptainTitleName(ESolidCaptainTitle::Outcast)));
	TestTrue(TEXT("the village message is shown"), Recorded.bShowMessage);
	TestEqual(
		TEXT("message id"),
		FString(Recorded.MessageId ? Recorded.MessageId : TEXT("")),
		FString(SolidMessages::IdDrivenFromVillage));

	TArray<USolidJournal::FRow> Rows;
	State.GetJournal()->CollectRows(Rows);
	bool bNamed = false;
	bool bDetail = false;
	const TCHAR* MessageText = SolidMessages::TextFor(SolidMessages::IdDrivenFromVillage);
	for (const USolidJournal::FRow& JournalRow : Rows)
	{
		if (JournalRow.Kind == USolidJournal::ERowKind::Entry
			&& JournalRow.Text == FString(TEXT("Driven from the village")))
		{
			bNamed = true;
		}
		if (JournalRow.Kind == USolidJournal::ERowKind::Detail
			&& JournalRow.Text.Contains(TEXT("Title Outcast"))
			&& MessageText
			&& JournalRow.Text.Contains(MessageText))
		{
			bDetail = true;
		}
	}
	TestTrue(TEXT("the journal names the event"), bNamed);
	TestTrue(TEXT("the journal records the message and title"), bDetail);

	const int32 FiredCount = State.FiredOrder.Num();
	const int32 JournalCount = State.GetJournal()->Entries.Num();
	const SolidEvents::FResult Again = SolidEvents::MarkComplete(State, StateCaptain, SolidEvents::IdDrivenFromVillage);
	TestFalse(TEXT("a second portal does not record it again"), Again.bFired);
	TestEqual(TEXT("fired once"), State.FiredOrder.Num(), FiredCount);
	TestEqual(TEXT("one journal line"), State.GetJournal()->Entries.Num(), JournalCount);

	USolidGameState& Empty = *NewObject<USolidGameState>();
	USolidCaptain& EmptyCaptain = *NewObject<USolidCaptain>();
	TestFalse(TEXT("an unknown id does nothing"), SolidEvents::MarkComplete(Empty, EmptyCaptain, TEXT("missing")).bFired);
	TestEqual(TEXT("unknown id leaves the journal empty"), Empty.FiredOrder.Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
