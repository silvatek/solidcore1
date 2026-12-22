#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Company/SolidCaptain.h"
#include "Inventory/SolidInventory.h"
#include "Inventory/SolidItemType.h"
#include "Inventory/SolidStorage.h"
#include "Menus/SolidMainMenu.h"
#include "Events/SolidEncounter.h"
#include "Events/SolidEncounters.h"
#include "Lairs/SolidLair.h"
#include "Autoplay/SolidAutoPlay.h"
#include "Sight/SolidSight.h"
#include "SolidCharacter.h"
#include "SolidGameInstance.h"
#include "SolidGameState.h"
#include "Towns/SolidTowns.h"
#include "Strongholds/SolidStronghold.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayStepsTest,
	"SolidCore1.AutoPlay.Steps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayStepsTest::RunTest(const FString& Parameters)
{
	const TCHAR* Names[] = {
		TEXT("Walk to Iglin Bridge encounter"),
		TEXT("Wake in the cave"),
		TEXT("Disable the Iglin Bridge encounter"),
		TEXT("Move to the stand"),
		TEXT("Craft the torch"),
		TEXT("Equip the torch"),
		TEXT("Equip the sword"),
		TEXT("Move to the entrance"),
		TEXT("Leave the cave"),
		TEXT("Take playshot"),
		TEXT("Walk to Iglin"),
		TEXT("Close the driven-out message"),
		TEXT("Walk to the Iglin tunnels"),
		TEXT("Enter the Iglin tunnels"),
		TEXT("Move to the Iglin tunnels exit"),
		TEXT("Leave the Iglin tunnels"),
		TEXT("Walk to Relion"),
		TEXT("Walk to Kanfold"),
		TEXT("Walk to Dragongate"),
	};
	const FSolidAutoPlay::EStepType Types[] = {
		FSolidAutoPlay::EStepType::WalkTo,
		FSolidAutoPlay::EStepType::WakeInStronghold,
		FSolidAutoPlay::EStepType::DisableEncounter,
		FSolidAutoPlay::EStepType::MoveTo,
		FSolidAutoPlay::EStepType::CraftItem,
		FSolidAutoPlay::EStepType::EquipItem,
		FSolidAutoPlay::EStepType::EquipItem,
		FSolidAutoPlay::EStepType::MoveTo,
		FSolidAutoPlay::EStepType::ExitStronghold,
		FSolidAutoPlay::EStepType::TakePlayshot,
		FSolidAutoPlay::EStepType::WalkTo,
		FSolidAutoPlay::EStepType::CloseMessage,
		FSolidAutoPlay::EStepType::WalkTo,
		FSolidAutoPlay::EStepType::EnterLair,
		FSolidAutoPlay::EStepType::MoveTo,
		FSolidAutoPlay::EStepType::ExitLair,
		FSolidAutoPlay::EStepType::WalkTo,
		FSolidAutoPlay::EStepType::WalkTo,
		FSolidAutoPlay::EStepType::WalkTo,
	};
	TestTrue(
		TEXT("each named row has a type"),
		UE_ARRAY_COUNT(Types) == UE_ARRAY_COUNT(Names));
	TestTrue(
		TEXT("the script holds those rows"),
		FSolidAutoPlay::ScriptCount >= static_cast<int32>(UE_ARRAY_COUNT(Names)));

	const FSolidAutoPlay::FStep& EncounterWalk = FSolidAutoPlay::Script[0];
	TestEqual(
		TEXT("the opening row walks to a mark"),
		static_cast<uint8>(EncounterWalk.Walk),
		static_cast<uint8>(FSolidAutoPlay::EWalk::Marker));
	TestEqual(
		TEXT("that mark is an encounter"),
		static_cast<uint8>(EncounterWalk.MarkKind),
		static_cast<uint8>(ESolidWorldChartMarkKind::Encounter));
	TestEqual(
		TEXT("the mark is Iglin Bridge"),
		FString(EncounterWalk.MarkName),
		FString(TEXT("Iglin Bridge")));

	const TCHAR* TownWalks[] = {
		TEXT("Walk to Iglin"),
		TEXT("Walk to Relion"),
		TEXT("Walk to Kanfold"),
		TEXT("Walk to Dragongate"),
	};
	const TCHAR* TownMarks[] = {
		TEXT("Iglin"),
		TEXT("Relion"),
		TEXT("Kanfold"),
		TEXT("Dragongate"),
	};
	for (int32 TownIndex = 0; TownIndex < UE_ARRAY_COUNT(TownWalks); ++TownIndex)
	{
		const FSolidAutoPlay::FStep* TownWalk = nullptr;
		for (int32 Index = 0; Index < FSolidAutoPlay::ScriptCount; ++Index)
		{
			if (FCString::Strcmp(FSolidAutoPlay::Script[Index].Name, TownWalks[TownIndex]) == 0)
			{
				TownWalk = &FSolidAutoPlay::Script[Index];
				break;
			}
		}
		TestTrue(TEXT("the script walks to that town"), TownWalk != nullptr);
		TestEqual(
			TEXT("the town walk is a marker walk"),
			static_cast<uint8>(TownWalk ? TownWalk->Walk : FSolidAutoPlay::EWalk::Hexes),
			static_cast<uint8>(FSolidAutoPlay::EWalk::Marker));
		TestEqual(
			TEXT("that mark is a town"),
			static_cast<uint8>(TownWalk ? TownWalk->MarkKind : ESolidWorldChartMarkKind::Encounter),
			static_cast<uint8>(ESolidWorldChartMarkKind::Town));
		TestEqual(
			TEXT("the mark name is the town"),
			TownWalk ? FString(TownWalk->MarkName) : FString(),
			FString(TownMarks[TownIndex]));
	}

	const FSolidAutoPlay::FStep* TunnelWalk = nullptr;
	for (int32 Index = 0; Index < FSolidAutoPlay::ScriptCount; ++Index)
	{
		if (FCString::Strcmp(FSolidAutoPlay::Script[Index].Name, TEXT("Walk to the Iglin tunnels")) == 0)
		{
			TunnelWalk = &FSolidAutoPlay::Script[Index];
			break;
		}
	}
	TestTrue(TEXT("the script walks to the Iglin tunnels"), TunnelWalk != nullptr);
	TestEqual(
		TEXT("the tunnels walk is a marker walk"),
		static_cast<uint8>(TunnelWalk ? TunnelWalk->Walk : FSolidAutoPlay::EWalk::Hexes),
		static_cast<uint8>(FSolidAutoPlay::EWalk::Marker));
	TestEqual(
		TEXT("that mark is a lair entrance"),
		static_cast<uint8>(TunnelWalk ? TunnelWalk->MarkKind : ESolidWorldChartMarkKind::Town),
		static_cast<uint8>(ESolidWorldChartMarkKind::LairEntrance));
	TestEqual(
		TEXT("the mark is Iglin tunnels"),
		TunnelWalk ? FString(TunnelWalk->MarkName) : FString(),
		FString(TEXT("Iglin tunnels")));

	int32 Search = 0;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
	{
		int32 Found = INDEX_NONE;
		for (int32 StepIndex = Search; StepIndex < FSolidAutoPlay::ScriptCount; ++StepIndex)
		{
			if (FCString::Strcmp(FSolidAutoPlay::Script[StepIndex].Name, Names[Index]) == 0)
			{
				Found = StepIndex;
				break;
			}
		}
		TestTrue(TEXT("step name"), Found != INDEX_NONE);
		if (Found == INDEX_NONE)
		{
			return false;
		}
		TestEqual(
			TEXT("step type"),
			static_cast<uint8>(FSolidAutoPlay::Script[Found].Type),
			static_cast<uint8>(Types[Index]));
		Search = Found + 1;
	}

	TestTrue(
		TEXT("a stuck step stops after 4 seconds"),
		FMath::IsNearlyEqual(FSolidAutoPlay::StallSeconds, 4.f));
	TestTrue(
		TEXT("a message stays up for one second"),
		FMath::IsNearlyEqual(FSolidAutoPlay::MessagePauseSeconds, 1.f));
	const FSolidAutoPlay::FStep* Close = nullptr;
	for (int32 Index = 0; Index < FSolidAutoPlay::ScriptCount; ++Index)
	{
		if (FSolidAutoPlay::Script[Index].Type == FSolidAutoPlay::EStepType::CloseMessage)
		{
			Close = &FSolidAutoPlay::Script[Index];
			break;
		}
	}
	TestTrue(TEXT("the script closes a message"), Close != nullptr);
	TestTrue(
		TEXT("the driven-out close uses that pause"),
		Close && FMath::IsNearlyEqual(Close->PauseSeconds, 1.f));
	const FSolidAutoPlay::FStep* Disable = nullptr;
	for (int32 Index = 0; Index < FSolidAutoPlay::ScriptCount; ++Index)
	{
		if (FSolidAutoPlay::Script[Index].Type == FSolidAutoPlay::EStepType::DisableEncounter)
		{
			Disable = &FSolidAutoPlay::Script[Index];
			break;
		}
	}
	TestTrue(TEXT("the script disables an encounter"), Disable != nullptr);
	TestEqual(
		TEXT("that encounter is Iglin Bridge"),
		Disable ? FString(Disable->EncounterName) : FString(),
		FString(TEXT("Iglin Bridge")));

	const FSolidAutoPlay::FStep* Enter = nullptr;
	const FSolidAutoPlay::FStep* Run = nullptr;
	const FSolidAutoPlay::FStep* Leave = nullptr;
	for (int32 Index = 0; Index < FSolidAutoPlay::ScriptCount; ++Index)
	{
		const FSolidAutoPlay::FStep& Step = FSolidAutoPlay::Script[Index];
		if (FCString::Strcmp(Step.Name, TEXT("Enter the Iglin tunnels")) == 0)
		{
			Enter = &Step;
		}
		else if (FCString::Strcmp(Step.Name, TEXT("Move to the Iglin tunnels exit")) == 0)
		{
			Run = &Step;
		}
		else if (FCString::Strcmp(Step.Name, TEXT("Leave the Iglin tunnels")) == 0)
		{
			Leave = &Step;
		}
	}
	TestTrue(TEXT("the script enters a lair"), Enter != nullptr);
	TestTrue(TEXT("the script walks a lair"), Run != nullptr);
	TestTrue(TEXT("the script leaves a lair"), Leave != nullptr);
	TestEqual(
		TEXT("enter uses the Iglin tunnels id"),
		Enter ? FString(Enter->LairId) : FString(),
		FString(SolidLair::IdIglinTunnels));
	TestEqual(
		TEXT("the run uses the Iglin tunnels id"),
		Run ? FString(Run->LairId) : FString(),
		FString(SolidLair::IdIglinTunnels));
	TestEqual(
		TEXT("leave uses the Iglin tunnels id"),
		Leave ? FString(Leave->LairId) : FString(),
		FString(SolidLair::IdIglinTunnels));
	TestEqual(
		TEXT("enter is the Iglin Tunnels Entrance"),
		static_cast<int32>(Enter ? Enter->EndMarker : 0),
		static_cast<int32>(SolidLair::Entrance));
	TestEqual(
		TEXT("the run walks to the Iglin Tunnels Exit"),
		static_cast<int32>(Run ? Run->EndMarker : 0),
		static_cast<int32>(SolidLair::Exit));
	TestEqual(
		TEXT("leave is the Iglin Tunnels Exit"),
		static_cast<int32>(Leave ? Leave->EndMarker : 0),
		static_cast<int32>(SolidLair::Exit));

	const FIntPoint MouthX = SolidLair::CellOf(SolidLair::Entrance);
	const FIntPoint MouthY = SolidLair::CellOf(SolidLair::Exit);
	TArray<FIntPoint> RunCells;
	TestTrue(
		TEXT("the straight run joins the mouths"),
		FSolidAutoPlay::LairCells(
			SolidLair::IdIglinTunnels,
			SolidLair::Entrance,
			SolidLair::Exit,
			RunCells));
	TestTrue(TEXT("the mouths share a row"), MouthX.Y == MouthY.Y && MouthX.X < MouthY.X);
	TestEqual(TEXT("the run is the straight line"), RunCells.Num(), MouthY.X - MouthX.X + 1);
	for (int32 Index = 0; Index < RunCells.Num(); ++Index)
	{
		TestEqual(TEXT("run column"), RunCells[Index].X, MouthX.X + Index);
		TestEqual(TEXT("run row"), RunCells[Index].Y, MouthX.Y);
	}

	TArray<FIntPoint> Back;
	TestTrue(
		TEXT("the run walks back to the Iglin Tunnels Entrance"),
		FSolidAutoPlay::LairCells(
			SolidLair::IdIglinTunnels,
			SolidLair::Exit,
			SolidLair::Entrance,
			Back));
	TestEqual(TEXT("the way back is the same length"), Back.Num(), RunCells.Num());
	if (Back.Num() == RunCells.Num())
	{
		for (int32 Index = 0; Index < RunCells.Num(); ++Index)
		{
			TestEqual(TEXT("way back column"), Back[Index].X, RunCells[RunCells.Num() - 1 - Index].X);
			TestEqual(TEXT("way back row"), Back[Index].Y, RunCells[RunCells.Num() - 1 - Index].Y);
		}
	}

	TArray<FIntPoint> Same;
	TestTrue(
		TEXT("a mouth path can stay on that mouth"),
		FSolidAutoPlay::LairCells(
			SolidLair::IdIglinTunnels,
			SolidLair::Entrance,
			SolidLair::Entrance,
			Same));
	TestEqual(TEXT("one cell"), Same.Num(), 1);

	TArray<FIntPoint> Missing;
	TestFalse(
		TEXT("an unknown lair has no path"),
		FSolidAutoPlay::LairCells(
			TEXT("00000000"),
			SolidLair::Entrance,
			SolidLair::Exit,
			Missing));
	TArray<FIntPoint> Rock;
	TestFalse(
		TEXT("rock is not a path"),
		FSolidAutoPlay::LairCells(
			SolidLair::IdIglinTunnels,
			FIntPoint(MouthX.X - 1, MouthX.Y),
			MouthY,
			Rock));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayMenuTest,
	"SolidCore1.AutoPlay.Menu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayMenuTest::RunTest(const FString& Parameters)
{
	const TCHAR* Labels[] = {
		TEXT("Use portal"),
		TEXT("Journal"),
		TEXT("Build squad"),
		TEXT("Character editor"),
		TEXT("Full-playthrough"),
		TEXT("Credits"),
		TEXT("Exit Game"),
	};
	const ESolidMainMenuItem Items[] = {
		ESolidMainMenuItem::UsePortal,
		ESolidMainMenuItem::Journal,
		ESolidMainMenuItem::BuildSquad,
		ESolidMainMenuItem::CharacterEditor,
		ESolidMainMenuItem::AutoPlay,
		ESolidMainMenuItem::Credits,
		ESolidMainMenuItem::ExitGame,
	};
	const ESolidMainMenuAction Actions[] = {
		ESolidMainMenuAction::OpenPortal,
		ESolidMainMenuAction::ShowJournal,
		ESolidMainMenuAction::OpenSquad,
		ESolidMainMenuAction::OpenCharacterEditor,
		ESolidMainMenuAction::StartAutoPlay,
		ESolidMainMenuAction::ShowCredits,
		ESolidMainMenuAction::Quit,
	};

	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	TestEqual(TEXT("seven rows"), Entries.Num(), static_cast<int32>(UE_ARRAY_COUNT(Labels)));
	if (Entries.Num() != UE_ARRAY_COUNT(Labels))
	{
		return false;
	}

	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Labels); ++Index)
	{
		TestEqual(TEXT("row label"), Entries[Index].Label, FString(Labels[Index]));
		TestEqual(
			TEXT("row item"),
			static_cast<uint8>(Entries[Index].Item),
			static_cast<uint8>(Items[Index]));
		TestEqual(
			TEXT("row action"),
			static_cast<uint8>(SolidMainMenu::ActionForItem(Entries[Index].Item)),
			static_cast<uint8>(Actions[Index]));
	}

	TestEqual(TEXT("the HUD line"), FString(FSolidAutoPlay::Label()), FString(TEXT("Auto play")));
	TestEqual(TEXT("key 5 is Full-playthrough"), Entries[4].Label, FString(TEXT("Full-playthrough")));
	TestEqual(TEXT("key 6 is Credits"), Entries[5].Label, FString(TEXT("Credits")));
	TestEqual(TEXT("key 7 is Exit Game"), Entries[6].Label, FString(TEXT("Exit Game")));
	TestEqual(
		TEXT("Credits stays immediately before Exit Game"),
		static_cast<uint8>(Entries[5].Item),
		static_cast<uint8>(ESolidMainMenuItem::Credits));
	FSolidMainMenuEntry PastEnd;
	TestFalse(TEXT("key 8 has no row"), SolidMainMenu::FindEntry(7, PastEnd));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayDimTest,
	"SolidCore1.AutoPlay.Dim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayDimTest::RunTest(const FString& Parameters)
{
	USolidGameState* Spawned = NewObject<USolidGameState>();
	USolidCaptain* SpawnedCaptain = NewObject<USolidCaptain>();
	TestNotNull(TEXT("play state"), Spawned);
	TestNotNull(TEXT("captain"), SpawnedCaptain);
	if (!Spawned || !SpawnedCaptain)
	{
		return false;
	}

	TestTrue(TEXT("a new game can start"), FSolidAutoPlay::CanStart(*Spawned));
	TestFalse(TEXT("the row starts bright"), Spawned->bAutoPlayDim);
	SolidEvents::NotifyOccupiedTown(*Spawned, *SpawnedCaptain, SolidTowns::Iglin);
	TestTrue(TEXT("arriving in Iglin leaves the row available"), FSolidAutoPlay::CanStart(*Spawned));
	TestFalse(TEXT("spawn does not dim the row"), Spawned->bAutoPlayDim);

	SolidEvents::NotifyOccupiedTown(*Spawned, *SpawnedCaptain, INDEX_NONE);
	TestFalse(TEXT("leaving Iglin dims the row"), FSolidAutoPlay::CanStart(*Spawned));
	TestTrue(TEXT("the flag stays set"), Spawned->bAutoPlayDim);
	SolidEvents::NotifyOccupiedTown(*Spawned, *SpawnedCaptain, SolidTowns::Iglin);
	TestFalse(TEXT("walking back into Iglin leaves the row dim"), FSolidAutoPlay::CanStart(*Spawned));

	USolidGameState* Portaled = NewObject<USolidGameState>();
	USolidCaptain* PortaledCaptain = NewObject<USolidCaptain>();
	SolidEvents::NotifyOccupiedTown(*Portaled, *PortaledCaptain, SolidTowns::Iglin);
	SolidEvents::NotifyOccupiedTown(*Portaled, *PortaledCaptain, SolidTowns::Relion);
	TestTrue(TEXT("a portal out of Iglin dims the row"), Portaled->bAutoPlayDim);

	USolidGameState* Stepped = NewObject<USolidGameState>();
	USolidCaptain* SteppedCaptain = NewObject<USolidCaptain>();
	TestNotNull(TEXT("step state"), Stepped);
	TestNotNull(TEXT("step captain"), SteppedCaptain);
	if (!Stepped || !SteppedCaptain)
	{
		return false;
	}
	FSolidAutoPlay Steps;
	Steps.NoteCaptainPlace(*Stepped, FVector::ZeroVector);
	Steps.NoteCaptainPlace(*Stepped, FVector(0.f, 5000.f, 0.f));
	TestFalse(TEXT("a place before arrival is not a move"), Stepped->bAutoPlayDim);
	SolidEvents::NotifyOccupiedTown(*Stepped, *SteppedCaptain, SolidTowns::Iglin);
	const FVector Arrival(100.f, 200.f, 0.f);
	Steps.NoteCaptainPlace(*Stepped, Arrival);
	TestFalse(TEXT("the arrival place is not a move"), Stepped->bAutoPlayDim);
	Steps.NoteCaptainPlace(*Stepped, Arrival + FVector(FSolidAutoPlay::MovedCm + 1.f, 0.f, 0.f));
	TestTrue(TEXT("a step away dims the row"), Stepped->bAutoPlayDim);
	TestFalse(TEXT("Full-playthrough cannot start after a move"), FSolidAutoPlay::CanStart(*Stepped));
	TestTrue(TEXT("Companion parade can start after a move"), FSolidAutoPlay::CanStart(*Stepped, 1));

	USolidGameState* Started = NewObject<USolidGameState>();
	USolidCaptain* StartedCaptain = NewObject<USolidCaptain>();
	FSolidAutoPlay Play;
	TestFalse(TEXT("the script is idle"), Play.IsRunning());
	Play.Start(*Started);
	TestTrue(TEXT("choosing the row starts the script"), Play.IsRunning());
	TestFalse(TEXT("choosing the row leaves it bright"), Started->bAutoPlayDim);
	TestTrue(TEXT("a second start is still allowed"), FSolidAutoPlay::CanStart(*Started));
	Play.Stop();
	TestFalse(TEXT("Esc clears the script"), Play.IsRunning());
	TestFalse(TEXT("Esc before a move leaves the flag clear"), Started->bAutoPlayDim);
	TestTrue(TEXT("Esc before a move leaves the row available"), FSolidAutoPlay::CanStart(*Started));

	Play.Start(*Started);
	SolidEvents::NotifyOccupiedTown(*Started, *StartedCaptain, SolidTowns::Iglin);
	Play.NoteCaptainPlace(*Started, Arrival);
	Play.NoteCaptainPlace(*Started, Arrival + FVector(FSolidAutoPlay::MovedCm + 10.f, 0.f, 0.f));
	TestTrue(TEXT("a script move leaves the script running"), Play.IsRunning());
	TestTrue(TEXT("a script move dims a later start"), Started->bAutoPlayDim);
	SolidEvents::NotifyOccupiedTown(*Started, *StartedCaptain, INDEX_NONE);
	TestTrue(TEXT("leaving Iglin does not stop a running script"), Play.IsRunning());

	Play.Stop();
	TestFalse(TEXT("Esc clears the script after a move"), Play.IsRunning());
	TestFalse(TEXT("the dim row does not start again"), FSolidAutoPlay::CanStart(*Started));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayLaunchTest,
	"SolidCore1.AutoPlay.Launch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayLaunchTest::RunTest(const FString& Parameters)
{
	FString Name;
	TestTrue(
		TEXT("-Autoplay=Full-playthrough names that script"),
		FSolidAutoPlay::LaunchName(TEXT("-Autoplay=Full-playthrough"), Name));
	TestEqual(TEXT("the name is Full-playthrough"), Name, FString(TEXT("Full-playthrough")));
	TestEqual(TEXT("that name is the first script"), FSolidAutoPlay::FindScript(*Name), 0);

	TestTrue(
		TEXT("a quoted name keeps its space"),
		FSolidAutoPlay::LaunchName(TEXT("-Autoplay=\"Companion parade\""), Name));
	TestEqual(TEXT("the name is Companion parade"), Name, FString(TEXT("Companion parade")));
	TestEqual(TEXT("that name is the second script"), FSolidAutoPlay::FindScript(*Name), 1);

	FString CompanyId;
	TestTrue(
		TEXT("-Company= names that company"),
		USolidGameInstance::LaunchCompanyId(
			TEXT("-Company=d4468a25-495b-41ed-b26b-3a084a3cb94d"),
			CompanyId));
	TestEqual(
		TEXT("the company id is that uuid"),
		CompanyId,
		FString(TEXT("d4468a25-495b-41ed-b26b-3a084a3cb94d")));
	TestFalse(
		TEXT("an ordinary launch names no company"),
		USolidGameInstance::LaunchCompanyId(TEXT("-log"), CompanyId));
	TestFalse(
		TEXT("a missing command line names no company"),
		USolidGameInstance::LaunchCompanyId(nullptr, CompanyId));

	TestFalse(TEXT("an ordinary launch names nothing"), FSolidAutoPlay::LaunchName(TEXT("-log"), Name));
	TestFalse(TEXT("a missing command line names nothing"), FSolidAutoPlay::LaunchName(nullptr, Name));
	TestEqual(TEXT("an unknown name has no script"), FSolidAutoPlay::FindScript(TEXT("Missing")), INDEX_NONE);

	USolidGameState* State = NewObject<USolidGameState>();
	TestNotNull(TEXT("play state"), State);
	if (!State)
	{
		return false;
	}
	FSolidAutoPlay Play;
	Play.Start(*State, 1);
	TestTrue(TEXT("the named script is running"), Play.IsRunning());
	TestEqual(
		TEXT("the running script is Companion parade"),
		FString(Play.RunningName()),
		FString(TEXT("Companion parade")));
	Play.Start(*State);
	TestEqual(
		TEXT("the menu starts Full-playthrough"),
		FString(Play.RunningName()),
		FString(TEXT("Full-playthrough")));
	TestFalse(TEXT("the menu start is not a launch"), Play.HasHandledLaunch());

	TestTrue(TEXT("the launch starts its script"), Play.BeginLaunch(*State, 1));
	TestTrue(TEXT("the launch is remembered"), Play.HasHandledLaunch());
	TestEqual(
		TEXT("the launch selected Companion parade"),
		FString(Play.RunningName()),
		FString(TEXT("Companion parade")));
	TestFalse(TEXT("a running launch does not quit yet"), Play.ShouldQuit());
	FSolidAutoPlay MenuStop;
	MenuStop.Start(*State);
	MenuStop.Stop();
	TestFalse(TEXT("stopping a menu script does not quit"), MenuStop.ShouldQuit());
	TestFalse(TEXT("a second launch leaves the script"), Play.BeginLaunch(*State, 0));
	TestEqual(
		TEXT("the running script stays Companion parade"),
		FString(Play.RunningName()),
		FString(TEXT("Companion parade")));
	Play.Stop();
	TestTrue(TEXT("a finished launch quits"), Play.ShouldQuit());
	Play.ClearQuit();
	TestFalse(TEXT("the quit is asked for once"), Play.ShouldQuit());

	FSolidAutoPlay Held;
	TestTrue(TEXT("a held launch starts"), Held.BeginLaunch(*State, 1));
	Held.HoldQuitUntilPlayshotWritten();
	Held.Stop();
	TestFalse(TEXT("the quit waits for the playshot"), Held.ShouldQuit());
	Held.ReleaseQuitHold();
	TestTrue(TEXT("the written playshot lets the quit through"), Held.ShouldQuit());

	FSolidAutoPlay Unknown;
	TestFalse(TEXT("an unknown script does not start"), Unknown.BeginLaunch(*State, INDEX_NONE));
	TestFalse(TEXT("an unknown script leaves the runner idle"), Unknown.IsRunning());
	TestTrue(TEXT("an unknown script is still remembered"), Unknown.HasHandledLaunch());
	TestFalse(TEXT("a later launch does not start after that"), Unknown.BeginLaunch(*State, 0));
	TestFalse(TEXT("the runner stays idle"), Unknown.IsRunning());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayKeysTest,
	"SolidCore1.AutoPlay.Keys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayKeysTest::RunTest(const FString& Parameters)
{
	ASolidCharacter* Character = NewObject<ASolidCharacter>();
	TestNotNull(TEXT("character"), Character);
	if (!Character)
	{
		return false;
	}

	FVector2D Stick = FVector2D::ZeroVector;
	TestTrue(TEXT("W is mapped"), Character->StickForKey(EKeys::W, Stick));
	TestTrue(TEXT("W is forward"), Stick.Equals(FVector2D(0.f, 1.f)));
	TestTrue(TEXT("S is mapped"), Character->StickForKey(EKeys::S, Stick));
	TestTrue(TEXT("S is back"), Stick.Equals(FVector2D(0.f, -1.f)));
	TestTrue(TEXT("D is mapped"), Character->StickForKey(EKeys::D, Stick));
	TestTrue(TEXT("D is right"), Stick.Equals(FVector2D(1.f, 0.f)));
	TestTrue(TEXT("A is mapped"), Character->StickForKey(EKeys::A, Stick));
	TestTrue(TEXT("A is left"), Stick.Equals(FVector2D(-1.f, 0.f)));
	TestFalse(TEXT("a click is not a move key"), Character->StickForKey(EKeys::LeftMouseButton, Stick));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayTorchTest,
	"SolidCore1.AutoPlay.Torch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayTorchTest::RunTest(const FString& Parameters)
{
	SolidInventory::FLoadout Loadout;
	SolidInventory::Clear(Loadout);
	SolidStorage::FContainer Chest = SolidStorage::StartingCaveChest();
	const int32 Body = SolidInventory::WornIndex(SolidInventory::ESlot::Body);
	const int32 Main = SolidInventory::WornIndex(SolidInventory::ESlot::MainHand);
	const int32 Off = SolidInventory::WornIndex(SolidInventory::ESlot::OffHand);
	const int32 Stick = SolidStorage::Index(1, 1);
	const int32 Pitch = SolidStorage::Index(0, 2);
	const int32 Sword = SolidStorage::Index(0, 0);
	const int32 Boots = SolidStorage::Index(1, 0);
	const int32 Coins = SolidStorage::Index(0, 1);
	const int32 Empty = SolidStorage::Index(1, 2);
	if (Body == INDEX_NONE || Main == INDEX_NONE || Off == INDEX_NONE || Stick == INDEX_NONE
		|| Pitch == INDEX_NONE || Sword == INDEX_NONE || Boots == INDEX_NONE || Coins == INDEX_NONE
		|| Empty == INDEX_NONE)
	{
		AddError(TEXT("a slot index is missing"));
		return false;
	}

	TestTrue(TEXT("the body starts in rags"), Loadout.Worn[Body].Is(SolidItemType::IdRags));
	TestTrue(TEXT("the hands start empty"), Loadout.Worn[Main].IsEmpty());
	TestTrue(TEXT("one stick and one pitch make a torch"), FSolidAutoPlay::CraftTorch(Loadout, Chest));
	TestTrue(
		TEXT("the torch goes to the off-hand"),
		FSolidAutoPlay::EquipItem(
			Loadout,
			&Chest,
			SolidItemType::IdTorch,
			SolidInventory::ESlot::OffHand));
	TestTrue(
		TEXT("the rusty sword goes to the main hand"),
		FSolidAutoPlay::EquipItem(
			Loadout,
			&Chest,
			SolidItemType::IdRustySword,
			SolidInventory::ESlot::MainHand));

	TestTrue(TEXT("rags stay on the body"), Loadout.Worn[Body].Is(SolidItemType::IdRags));
	TestEqual(TEXT("one set of rags"), Loadout.Worn[Body].Count, 1);
	TestTrue(TEXT("the off-hand holds the torch"), Loadout.Worn[Off].Is(SolidItemType::IdTorch));
	TestEqual(TEXT("one torch"), Loadout.Worn[Off].Count, 1);
	TestTrue(TEXT("the main hand holds the rusty sword"), Loadout.Worn[Main].Is(SolidItemType::IdRustySword));
	TestEqual(TEXT("one rusty sword"), Loadout.Worn[Main].Count, 1);
	for (int32 Index = 0; Index < SolidInventory::WornCount; ++Index)
	{
		if (Index == Body || Index == Main || Index == Off)
		{
			continue;
		}
		TestTrue(TEXT("the other worn boxes stay empty"), Loadout.Worn[Index].IsEmpty());
	}
	for (int32 Index = 0; Index < SolidInventory::PackCount; ++Index)
	{
		TestTrue(TEXT("the pack is empty"), Loadout.Pack[Index].IsEmpty());
	}
	for (int32 Index = 0; Index < SolidInventory::CraftCount; ++Index)
	{
		TestTrue(TEXT("the craft slots are empty"), Loadout.Craft[Index].IsEmpty());
	}

	TestTrue(TEXT("the sword left the chest"), Chest.Slots[Sword].IsEmpty());
	TestTrue(TEXT("the boots stay"), Chest.Slots[Boots].Is(SolidItemType::IdOldBoots));
	TestEqual(TEXT("one pair of boots"), Chest.Slots[Boots].Count, 1);
	TestTrue(TEXT("the coins stay"), Chest.Slots[Coins].Is(SolidItemType::IdCoins));
	TestEqual(TEXT("the coin stack stays"), Chest.Slots[Coins].Count, SolidStorage::StartingCoinCount);
	TestTrue(TEXT("the sticks are back"), Chest.Slots[Stick].Is(SolidItemType::IdStick));
	TestEqual(TEXT("four sticks remain"), Chest.Slots[Stick].Count, SolidStorage::StartingStickCount - 1);
	TestTrue(TEXT("the pitch is back"), Chest.Slots[Pitch].Is(SolidItemType::IdPitch));
	TestEqual(TEXT("two pitch remain"), Chest.Slots[Pitch].Count, SolidStorage::StartingPitchCount - 1);
	TestTrue(TEXT("the last chest cell stays empty"), Chest.Slots[Empty].IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayDisableEncounterTest,
	"SolidCore1.AutoPlay.DisableEncounter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayDisableEncounterTest::RunTest(const FString& Parameters)
{
	USolidGameState* State = NewObject<USolidGameState>();
	TestNotNull(TEXT("play state"), State);
	if (!State)
	{
		return false;
	}

	TestFalse(
		TEXT("a new game places Iglin Bridge"),
		SolidEncounter::IsDisabled(*State, TEXT("Iglin Bridge")));
	SolidEncounter::Disable(*State, TEXT("Iglin Bridge"));
	TestTrue(
		TEXT("Disable records Iglin Bridge"),
		SolidEncounter::IsDisabled(*State, TEXT("Iglin Bridge")));
	TestTrue(
		TEXT("the catalog name matches without case"),
		SolidEncounter::IsDisabled(*State, TEXT("iglin bridge")));
	SolidEncounter::Disable(*State, TEXT("Iglin Bridge"));
	TestEqual(TEXT("a second disable is ignored"), State->DisabledEncounters.Num(), 1);
	TestFalse(TEXT("an empty name is not disabled"), SolidEncounter::IsDisabled(*State, TEXT("")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayKanfoldShowTest,
	"SolidCore1.AutoPlay.KanfoldShow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayKanfoldShowTest::RunTest(const FString& Parameters)
{
	const FSolidAutoPlay::FStep Aim = FSolidAutoPlay::FStep::AimRaven(
		TEXT("Aim raven high behind the squad"),
		FSolidAutoPlay::HighTrailPitchDeg,
		FSolidAutoPlay::HighTrailArmCm);
	TestEqual(
		TEXT("AimRaven type"),
		static_cast<uint8>(Aim.Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::AimRaven));
	TestTrue(
		TEXT("high trail looks down"),
		Aim.PitchDeg < 0.f
		&& FMath::IsNearlyEqual(Aim.PitchDeg, FSolidAutoPlay::HighTrailPitchDeg));
	TestTrue(
		TEXT("high trail pulls the boom out"),
		Aim.ArmCm > 450.f
		&& FMath::IsNearlyEqual(Aim.ArmCm, FSolidAutoPlay::HighTrailArmCm));
	TestTrue(TEXT("high trail stays behind the captain"), FMath::IsNearlyZero(Aim.YawOffsetDeg));

	const FSolidAutoPlay::FStep Form = FSolidAutoPlay::FStep::SelectBattlePlan(
		TEXT("Form Tight mob"),
		TEXT("Tight mob"));
	TestEqual(
		TEXT("SelectBattlePlan type"),
		static_cast<uint8>(Form.Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::SelectBattlePlan));
	TestEqual(TEXT("plan name"), FString(Form.PlanName), FString(TEXT("Tight mob")));

	const TCHAR* Plans[] = {
		TEXT("Line"),
		TEXT("Column"),
		TEXT("Loose mob"),
		TEXT("Tight mob"),
	};
	int32 Kanfold = INDEX_NONE;
	int32 Dragongate = INDEX_NONE;
	int32 AimIndex = INDEX_NONE;
	int32 PlanIndex = 0;
	int32 LastPlan = INDEX_NONE;
	for (int32 Index = 0; Index < FSolidAutoPlay::ScriptCount; ++Index)
	{
		const FSolidAutoPlay::FStep& Step = FSolidAutoPlay::Script[Index];
		if (FCString::Strcmp(Step.Name, TEXT("Walk to Kanfold")) == 0)
		{
			Kanfold = Index;
		}
		else if (Step.Type == FSolidAutoPlay::EStepType::AimRaven && AimIndex == INDEX_NONE)
		{
			AimIndex = Index;
			TestTrue(
				TEXT("Kanfold aims the high trail"),
				FMath::IsNearlyEqual(Step.PitchDeg, FSolidAutoPlay::HighTrailPitchDeg)
				&& FMath::IsNearlyEqual(Step.ArmCm, FSolidAutoPlay::HighTrailArmCm));
		}
		else if (Step.Type == FSolidAutoPlay::EStepType::SelectBattlePlan)
		{
			TestTrue(TEXT("those plans follow Kanfold"), Kanfold != INDEX_NONE && Index > Kanfold);
			if (PlanIndex < UE_ARRAY_COUNT(Plans))
			{
				TestEqual(TEXT("plan order"), FString(Step.PlanName), FString(Plans[PlanIndex]));
			}
			++PlanIndex;
			LastPlan = Index;
		}
		else if (FCString::Strcmp(Step.Name, TEXT("Walk to Dragongate")) == 0)
		{
			Dragongate = Index;
		}
	}
	TestTrue(TEXT("Kanfold is in the script"), Kanfold != INDEX_NONE);
	TestTrue(TEXT("the high trail is after Kanfold"), AimIndex != INDEX_NONE && AimIndex > Kanfold);
	TestEqual(TEXT("four plans"), PlanIndex, static_cast<int32>(UE_ARRAY_COUNT(Plans)));
	TestTrue(TEXT("Tight mob is last"), LastPlan != INDEX_NONE && LastPlan < Dragongate);
	TestTrue(TEXT("Dragongate follows Tight mob"), Dragongate == LastPlan + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayPausesTest,
	"SolidCore1.AutoPlay.Pauses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayPausesTest::RunTest(const FString& Parameters)
{
	TestTrue(
		TEXT("the default hold is one second"),
		FMath::IsNearlyEqual(FSolidAutoPlay::DefaultPauseSeconds, 1.f));
	TestTrue(
		TEXT("a message uses that hold"),
		FMath::IsNearlyEqual(
			FSolidAutoPlay::MessagePauseSeconds,
			FSolidAutoPlay::DefaultPauseSeconds));

	const FSolidAutoPlay::FStep Sword = FSolidAutoPlay::FStep::EquipItem(
		TEXT("Equip the sword"),
		SolidItemType::IdRustySword,
		SolidInventory::ESlot::MainHand)
		.ClosePage();
	TestTrue(TEXT("ClosePage marks the close"), Sword.bClosePage);
	TestTrue(
		TEXT("ClosePage holds one second"),
		FMath::IsNearlyEqual(Sword.PauseSeconds, FSolidAutoPlay::DefaultPauseSeconds));

	const FSolidAutoPlay::FStep Aim = FSolidAutoPlay::FStep::AimRaven(
		TEXT("Aim raven high behind the squad"),
		FSolidAutoPlay::HighTrailPitchDeg,
		FSolidAutoPlay::HighTrailArmCm);
	TestTrue(
		TEXT("AimRaven holds one second"),
		FMath::IsNearlyEqual(Aim.PauseSeconds, FSolidAutoPlay::DefaultPauseSeconds));

	const FSolidAutoPlay::FStep Form = FSolidAutoPlay::FStep::SelectBattlePlan(
		TEXT("Form Tight mob"),
		TEXT("Tight mob"));
	TestTrue(
		TEXT("SelectBattlePlan holds one second"),
		FMath::IsNearlyEqual(Form.PauseSeconds, FSolidAutoPlay::DefaultPauseSeconds));

	bool bFoundSword = false;
	for (int32 Index = 0; Index < FSolidAutoPlay::ScriptCount; ++Index)
	{
		const FSolidAutoPlay::FStep& Step = FSolidAutoPlay::Script[Index];
		if (Step.PauseSeconds > 0.f)
		{
			TestTrue(
				TEXT("a hold is one second"),
				FMath::IsNearlyEqual(Step.PauseSeconds, FSolidAutoPlay::DefaultPauseSeconds));
		}
		if (FCString::Strcmp(Step.Name, TEXT("Equip the sword")) == 0)
		{
			bFoundSword = true;
			TestTrue(TEXT("the cave sword closes the page"), Step.bClosePage);
			TestTrue(
				TEXT("the cave sword waits before that close"),
				FMath::IsNearlyEqual(Step.PauseSeconds, FSolidAutoPlay::DefaultPauseSeconds));
		}
	}
	TestTrue(TEXT("the cave sword is in the script"), bFoundSword);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayTrailYawTest,
	"SolidCore1.AutoPlay.TrailYaw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayTrailYawTest::RunTest(const FString& Parameters)
{
	float Yaw = 45.f;
	TestFalse(
		TEXT("a stand leaves the yaw"),
		FSolidAutoPlay::TrailYawDeg(FVector2D::ZeroVector, 0.f, Yaw));
	TestTrue(TEXT("that stand yaw stays"), FMath::IsNearlyEqual(Yaw, 45.f));

	TestTrue(
		TEXT("east looks east"),
		FSolidAutoPlay::TrailYawDeg(FVector2D(1.f, 0.f), 0.f, Yaw));
	TestTrue(TEXT("east yaw"), FMath::IsNearlyEqual(Yaw, 0.f));

	TestTrue(
		TEXT("north looks north"),
		FSolidAutoPlay::TrailYawDeg(FVector2D(0.f, 1.f), 0.f, Yaw));
	TestTrue(TEXT("north yaw"), FMath::IsNearlyEqual(Yaw, 90.f));

	TestTrue(
		TEXT("an offset turns from the walk"),
		FSolidAutoPlay::TrailYawDeg(FVector2D(1.f, 0.f), 10.f, Yaw));
	TestTrue(TEXT("offset yaw"), FMath::IsNearlyEqual(Yaw, 10.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayStage4Test,
	"SolidCore1.AutoPlay.Stage4",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayStage4Test::RunTest(const FString& Parameters)
{
	const TCHAR* Names[] = {
		TEXT("Walk to Dragongate"),
		TEXT("Walk to the Imperious site"),
		TEXT("Choose Imperious Tower"),
		TEXT("Wake in the tower"),
		TEXT("Leave the tower"),
		TEXT("Build squad Max"),
		TEXT("Build squad Morgan"),
		TEXT("Build squad Quinn"),
	};
	const FSolidAutoPlay::EStepType Types[] = {
		FSolidAutoPlay::EStepType::WalkTo,
		FSolidAutoPlay::EStepType::WalkTo,
		FSolidAutoPlay::EStepType::ChooseStronghold,
		FSolidAutoPlay::EStepType::WakeInStronghold,
		FSolidAutoPlay::EStepType::ExitStronghold,
		FSolidAutoPlay::EStepType::BuildSquad,
		FSolidAutoPlay::EStepType::BuildSquad,
		FSolidAutoPlay::EStepType::BuildSquad,
	};
	TestTrue(
		TEXT("each named row has a type"),
		UE_ARRAY_COUNT(Types) == UE_ARRAY_COUNT(Names));

	int32 Search = 0;
	const FSolidAutoPlay::FStep* FoundSteps[UE_ARRAY_COUNT(Names)] = {};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
	{
		int32 Found = INDEX_NONE;
		for (int32 StepIndex = Search; StepIndex < FSolidAutoPlay::ScriptCount; ++StepIndex)
		{
			if (FCString::Strcmp(FSolidAutoPlay::Script[StepIndex].Name, Names[Index]) == 0)
			{
				Found = StepIndex;
				break;
			}
		}
		TestTrue(TEXT("stage 4 step name"), Found != INDEX_NONE);
		if (Found == INDEX_NONE)
		{
			return false;
		}
		FoundSteps[Index] = &FSolidAutoPlay::Script[Found];
		TestEqual(
			TEXT("stage 4 step type"),
			static_cast<uint8>(FoundSteps[Index]->Type),
			static_cast<uint8>(Types[Index]));
		Search = Found + 1;
	}

	const FSolidAutoPlay::FStep* Site = FoundSteps[1];
	TestEqual(
		TEXT("the site walk is a marker walk"),
		static_cast<uint8>(Site->Walk),
		static_cast<uint8>(FSolidAutoPlay::EWalk::Marker));
	TestEqual(
		TEXT("that mark is a stronghold site"),
		static_cast<uint8>(Site->MarkKind),
		static_cast<uint8>(ESolidWorldChartMarkKind::StrongholdSite));
	TestEqual(
		TEXT("the mark is Imperious"),
		FString(Site->MarkName),
		FString(TEXT("Imperious")));

	const FSolidAutoPlay::FStep* Choice = FoundSteps[2];
	TestEqual(
		TEXT("the choice is Imperious"),
		static_cast<uint8>(Choice->StrongholdSize),
		static_cast<uint8>(ESolidStrongholdSize::Imperious));
	TestEqual(
		TEXT("the choice is a Tower"),
		static_cast<uint8>(Choice->StrongholdType),
		static_cast<uint8>(ESolidStrongholdType::Tower));

	const FSolidAutoPlay::FStep* LeaveTower = FoundSteps[4];
	TestEqual(
		TEXT("wake goes straight to the leave"),
		static_cast<uint8>(LeaveTower->Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::ExitStronghold));
	float DoorYaw = 0.f;
	TestTrue(
		TEXT("a door on -X has a look"),
		FSolidAutoPlay::TrailYawDeg(FVector2D(-1.f, 0.f), 0.f, DoorYaw));
	TestTrue(TEXT("the leave looks back at that door"), FMath::IsNearlyEqual(FMath::Abs(DoorYaw), 180.f, 0.1f));

	const TCHAR* Companions[] = { TEXT("Max"), TEXT("Morgan"), TEXT("Quinn") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Companions); ++Index)
	{
		const FSolidAutoPlay::FStep* Place = FoundSteps[5 + Index];
		TestEqual(
			TEXT("squad companion"),
			FString(Place->CompanionName),
			FString(Companions[Index]));
		TestTrue(
			TEXT("Quinn is the last page close"),
			Index < 2 ? !Place->bClosePage : Place->bClosePage);
	}
	TestEqual(TEXT("Quinn is the last row"), Search, FSolidAutoPlay::ScriptCount);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayScriptsTest,
	"SolidCore1.AutoPlay.Scripts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayScriptsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("ten scripts"), FSolidAutoPlay::ScriptsCount, 10);

	const FSolidAutoPlay::FScript& Full = FSolidAutoPlay::Scripts[0];
	TestEqual(TEXT("the first script is Full-playthrough"), FString(Full.Name), FString(TEXT("Full-playthrough")));
	TestTrue(TEXT("Full-playthrough uses the opening list"), Full.Steps == FSolidAutoPlay::Script);
	TestEqual(TEXT("Full-playthrough has every opening step"), Full.StepCount, FSolidAutoPlay::ScriptCount);
	TestTrue(TEXT("Full-playthrough is on the menu"), Full.bOnMenu);
	TestTrue(TEXT("Full-playthrough disables after a move"), Full.bDisableAfterMove);

	const FSolidAutoPlay::FScript& Parade = FSolidAutoPlay::Scripts[1];
	TestEqual(TEXT("the second script is Companion parade"), FString(Parade.Name), FString(TEXT("Companion parade")));
	TestTrue(TEXT("Companion parade uses its own list"), Parade.Steps == FSolidAutoPlay::Parade);
	TestEqual(TEXT("Companion parade has its steps"), Parade.StepCount, FSolidAutoPlay::ParadeCount);
	TestFalse(TEXT("Companion parade stays off the menu"), Parade.bOnMenu);
	TestFalse(TEXT("Companion parade stays available after a move"), Parade.bDisableAfterMove);

	const FSolidAutoPlay::FScript& Look = FSolidAutoPlay::Scripts[2];
	TestEqual(TEXT("the third script is Dragongate look"), FString(Look.Name), FString(TEXT("Dragongate look")));
	TestTrue(TEXT("Dragongate look uses its own list"), Look.Steps == FSolidAutoPlay::DragongateLook);
	TestEqual(TEXT("Dragongate look has its steps"), Look.StepCount, FSolidAutoPlay::DragongateLookCount);
	TestFalse(TEXT("Dragongate look stays off the menu"), Look.bOnMenu);
	TestFalse(TEXT("Dragongate look stays available after a move"), Look.bDisableAfterMove);

	const FSolidAutoPlay::FScript& Shot = FSolidAutoPlay::Scripts[3];
	TestEqual(TEXT("the fourth script is Playshot"), FString(Shot.Name), FString(TEXT("Playshot")));
	TestTrue(TEXT("Playshot uses its own list"), Shot.Steps == FSolidAutoPlay::Playshot);
	TestEqual(TEXT("Playshot has its steps"), Shot.StepCount, FSolidAutoPlay::PlayshotCount);
	TestFalse(TEXT("Playshot stays off the menu"), Shot.bOnMenu);
	TestFalse(TEXT("Playshot stays available after a move"), Shot.bDisableAfterMove);
	TestEqual(
		TEXT("Playshot waits first"),
		static_cast<uint8>(FSolidAutoPlay::Playshot[0].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::Pause));
	TestTrue(TEXT("the wait is three seconds"), FMath::IsNearlyEqual(FSolidAutoPlay::Playshot[0].PauseSeconds, 3.f));
	TestEqual(
		TEXT("Playshot captures last"),
		static_cast<uint8>(FSolidAutoPlay::Playshot[1].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));

	const FSolidAutoPlay::FScript& Cave = FSolidAutoPlay::Scripts[4];
	TestEqual(TEXT("the fifth script is Cave-stop"), FString(Cave.Name), FString(TEXT("Cave-stop")));
	TestTrue(TEXT("Cave-stop uses its own list"), Cave.Steps == FSolidAutoPlay::CaveStop);
	TestEqual(TEXT("Cave-stop has its steps"), Cave.StepCount, FSolidAutoPlay::CaveStopCount);
	TestFalse(TEXT("Cave-stop stays off the menu"), Cave.bOnMenu);
	TestFalse(TEXT("Cave-stop stays available after a move"), Cave.bDisableAfterMove);
	TestEqual(
		TEXT("Cave-stop walks to the bridge first"),
		static_cast<uint8>(FSolidAutoPlay::CaveStop[0].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::WalkTo));
	TestEqual(
		TEXT("the bridge is an encounter"),
		static_cast<uint8>(FSolidAutoPlay::CaveStop[0].MarkKind),
		static_cast<uint8>(ESolidWorldChartMarkKind::Encounter));
	TestEqual(
		TEXT("the encounter is Iglin Bridge"),
		FString(FSolidAutoPlay::CaveStop[0].MarkName),
		FString(TEXT("Iglin Bridge")));
	TestEqual(
		TEXT("Cave-stop then waits to wake"),
		static_cast<uint8>(FSolidAutoPlay::CaveStop[1].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::WakeInStronghold));
	TestEqual(
		TEXT("Cave-stop pauses before the picture"),
		static_cast<uint8>(FSolidAutoPlay::CaveStop[2].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::Pause));
	TestTrue(
		TEXT("that pause is three seconds"),
		FMath::IsNearlyEqual(FSolidAutoPlay::CaveStop[2].PauseSeconds, 3.f));
	TestEqual(
		TEXT("Cave-stop captures last"),
		static_cast<uint8>(FSolidAutoPlay::CaveStop[3].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));

	const FSolidAutoPlay::FScript& Resume = FSolidAutoPlay::Scripts[5];
	TestEqual(TEXT("the sixth script is Stronghold-resume"), FString(Resume.Name), FString(TEXT("Stronghold-resume")));
	TestTrue(TEXT("Stronghold-resume uses its own list"), Resume.Steps == FSolidAutoPlay::StrongholdResume);
	TestEqual(TEXT("Stronghold-resume has its steps"), Resume.StepCount, FSolidAutoPlay::StrongholdResumeCount);
	TestFalse(TEXT("Stronghold-resume stays off the menu"), Resume.bOnMenu);
	TestFalse(TEXT("Stronghold-resume stays available after a move"), Resume.bDisableAfterMove);
	TestEqual(
		TEXT("Stronghold-resume waits to wake first"),
		static_cast<uint8>(FSolidAutoPlay::StrongholdResume[0].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::WakeInStronghold));
	TestEqual(
		TEXT("Stronghold-resume pauses before the picture"),
		static_cast<uint8>(FSolidAutoPlay::StrongholdResume[1].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::Pause));
	TestTrue(
		TEXT("that pause is three seconds"),
		FMath::IsNearlyEqual(FSolidAutoPlay::StrongholdResume[1].PauseSeconds, 3.f));
	TestEqual(
		TEXT("Stronghold-resume captures last"),
		static_cast<uint8>(FSolidAutoPlay::StrongholdResume[2].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));

	const FSolidAutoPlay::FScript& MenuTest = FSolidAutoPlay::Scripts[6];
	TestEqual(TEXT("the seventh script is MenuTest"), FString(MenuTest.Name), FString(TEXT("MenuTest")));
	TestTrue(TEXT("MenuTest uses its own list"), MenuTest.Steps == FSolidAutoPlay::MenuTest);
	TestEqual(TEXT("MenuTest has its steps"), MenuTest.StepCount, FSolidAutoPlay::MenuTestCount);
	TestFalse(TEXT("MenuTest stays off the menu"), MenuTest.bOnMenu);
	TestFalse(TEXT("MenuTest stays available after a move"), MenuTest.bDisableAfterMove);
	TestEqual(
		TEXT("MenuTest opens the main menu"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[1].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::OpenMainMenu));
	TestEqual(
		TEXT("MenuTest pictures the main menu"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[3].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("MenuTest chooses Credits"),
		FSolidAutoPlay::MenuTest[4].MenuNumber,
		6);
	TestEqual(
		TEXT("MenuTest pictures credits"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[6].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("MenuTest closes credits with Close"),
		FString(FSolidAutoPlay::MenuTest[7].ButtonText),
		FString(TEXT("Close")));
	TestEqual(
		TEXT("MenuTest opens the main menu again"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[8].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::OpenMainMenu));
	TestEqual(
		TEXT("MenuTest chooses Use portal"),
		FSolidAutoPlay::MenuTest[10].MenuNumber,
		1);
	TestEqual(
		TEXT("MenuTest pictures the portal destinations"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[12].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("MenuTest cancels the portal destinations"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[13].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::CancelPanel));
	TestEqual(
		TEXT("MenuTest writes the first journal record"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[14].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::AddJournalRecord));
	TestEqual(
		TEXT("MenuTest writes the second journal record"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[15].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::AddJournalRecord));
	TestEqual(
		TEXT("MenuTest opens the main menu for the journal"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[16].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::OpenMainMenu));
	TestEqual(
		TEXT("MenuTest chooses Journal"),
		FSolidAutoPlay::MenuTest[17].MenuNumber,
		2);
	TestEqual(
		TEXT("MenuTest pictures the journal"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[19].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("MenuTest cancels the journal"),
		static_cast<uint8>(FSolidAutoPlay::MenuTest[20].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::CancelPanel));

	const FSolidAutoPlay::FScript& ExitClick = FSolidAutoPlay::Scripts[7];
	TestEqual(TEXT("the eighth script is Exit click"), FString(ExitClick.Name), FString(TEXT("Exit click")));
	TestTrue(TEXT("Exit click uses its own list"), ExitClick.Steps == FSolidAutoPlay::ExitClick);
	TestEqual(TEXT("Exit click has its steps"), ExitClick.StepCount, FSolidAutoPlay::ExitClickCount);
	TestFalse(TEXT("Exit click stays off the menu"), ExitClick.bOnMenu);
	TestEqual(TEXT("Exit click chooses Exit Game"), FSolidAutoPlay::ExitClick[2].MenuNumber, 7);
	TestEqual(TEXT("Exit click presses Cancel"), FString(FSolidAutoPlay::ExitClick[4].ButtonText), FString(TEXT("Cancel")));

	const FSolidAutoPlay::FScript& Furniture = FSolidAutoPlay::Scripts[8];
	TestEqual(TEXT("the ninth script is Furniture management"), FString(Furniture.Name), FString(TEXT("Furniture management")));
	TestTrue(TEXT("Furniture management uses its own list"), Furniture.Steps == FSolidAutoPlay::Furniture);
	TestEqual(TEXT("Furniture management has its steps"), Furniture.StepCount, FSolidAutoPlay::FurnitureCount);
	TestFalse(TEXT("Furniture management stays off the menu"), Furniture.bOnMenu);
	TestEqual(
		TEXT("Furniture management portals to Dragongate"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[0].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::PortalToMarker));
	TestEqual(
		TEXT("that portal names Dragongate"),
		FString(FSolidAutoPlay::Furniture[0].MarkName),
		FString(TEXT("Dragongate")));
	TestEqual(
		TEXT("Furniture management chooses Imperious Tower"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[2].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::ChooseStronghold));
	TestEqual(
		TEXT("that choice is Imperious"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[2].StrongholdSize),
		static_cast<uint8>(ESolidStrongholdSize::Imperious));
	TestEqual(
		TEXT("that choice is a Tower"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[2].StrongholdType),
		static_cast<uint8>(ESolidStrongholdType::Tower));
	TestEqual(
		TEXT("Furniture management wakes in the tower"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[3].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::WakeInStronghold));
	TestEqual(
		TEXT("Furniture management opens furnishings"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[4].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::OpenFurnishings));
	TestEqual(
		TEXT("Furniture management pauses with furnishings open"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[5].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::Pause));
	TestEqual(
		TEXT("Furniture management pictures the furnishings panel"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[6].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("Furniture management selects the chest"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[7].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::SelectFurniturePiece));
	TestEqual(TEXT("that piece is the chest"), FString(FSolidAutoPlay::Furniture[7].ItemId), FString(TEXT("Chest")));
	TestEqual(
		TEXT("Furniture management pictures the selected chest"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[8].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("Furniture management turns the chest 60 degrees"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[9].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TurnFurniture));
	TestEqual(
		TEXT("Furniture management pictures the turned chest"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[10].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("Furniture management moves the chest 2 hexes"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[11].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::MoveFurniture));
	TestEqual(TEXT("that move is 2 hexes"), FSolidAutoPlay::Furniture[11].MenuNumber, 2);
	TestEqual(
		TEXT("Furniture management pictures the moved chest"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[12].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("Furniture management drags the small table"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[13].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::DragFurnishing));
	TestEqual(TEXT("that drag is the small table"), FString(FSolidAutoPlay::Furniture[13].ItemId), FString(TEXT("Small Table")));
	TestEqual(
		TEXT("Furniture management pictures the placed table"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[14].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	TestEqual(
		TEXT("Furniture management closes furnishings"),
		static_cast<uint8>(FSolidAutoPlay::Furniture[15].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::ToggleArrange));
	const FSolidAutoPlay::FStep TurnChest = FSolidAutoPlay::FStep::TurnFurniture(
		TEXT("Turn the chest 60 degrees"));
	TestEqual(
		TEXT("TurnFurniture is that step"),
		static_cast<uint8>(TurnChest.Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TurnFurniture));
	const FSolidAutoPlay::FStep SelectChest = FSolidAutoPlay::FStep::SelectFurniturePiece(
		TEXT("Select the chest"),
		TEXT("Chest"));
	TestEqual(
		TEXT("SelectFurniturePiece is that step"),
		static_cast<uint8>(SelectChest.Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::SelectFurniturePiece));
	TestEqual(TEXT("SelectFurniturePiece names the chest"), FString(SelectChest.ItemId), FString(TEXT("Chest")));

	const FSolidAutoPlay::FScript& Squad = FSolidAutoPlay::Scripts[9];
	TestEqual(TEXT("the tenth script is Squad builder"), FString(Squad.Name), FString(TEXT("Squad builder")));
	TestTrue(TEXT("Squad builder uses its own list"), Squad.Steps == FSolidAutoPlay::SquadBuilder);
	TestEqual(TEXT("Squad builder has its steps"), Squad.StepCount, FSolidAutoPlay::SquadBuilderCount);
	TestFalse(TEXT("Squad builder stays off the menu"), Squad.bOnMenu);
	TestFalse(TEXT("Squad builder stays available after a move"), Squad.bDisableAfterMove);
	TestEqual(
		TEXT("Squad builder portals first"),
		static_cast<uint8>(FSolidAutoPlay::SquadBuilder[0].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::PortalToMarker));
	TestEqual(
		TEXT("Squad builder places Sam"),
		static_cast<uint8>(FSolidAutoPlay::SquadBuilder[1].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::BuildSquad));
	TestFalse(TEXT("Squad builder leaves the page open"), FSolidAutoPlay::SquadBuilder[1].bClosePage);
	TestEqual(
		TEXT("Squad builder waits on the page"),
		static_cast<uint8>(FSolidAutoPlay::SquadBuilder[2].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::Pause));
	TestEqual(
		TEXT("Squad builder pictures the page"),
		static_cast<uint8>(FSolidAutoPlay::SquadBuilder[3].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayParadeTest,
	"SolidCore1.AutoPlay.Parade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayParadeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("seven parade steps"), FSolidAutoPlay::ParadeCount, 7);
	const FSolidAutoPlay::FStep* Steps = FSolidAutoPlay::Parade;

	TestEqual(
		TEXT("portal comes first"),
		static_cast<uint8>(Steps[0].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::PortalToMarker));
	TestEqual(
		TEXT("the mark is a town"),
		static_cast<uint8>(Steps[0].MarkKind),
		static_cast<uint8>(ESolidWorldChartMarkKind::Town));
	TestEqual(TEXT("the mark is Dragongate"), FString(Steps[0].MarkName), FString(TEXT("Dragongate")));
	TestTrue(TEXT("no east or west offset"), FMath::IsNearlyEqual(Steps[0].OffsetXCm, 0.f));
	TestTrue(TEXT("ten metres south"), FMath::IsNearlyEqual(Steps[0].OffsetYCm, -1000.f));

	TestEqual(
		TEXT("Sam is placed"),
		static_cast<uint8>(Steps[1].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::BuildSquad));
	TestEqual(TEXT("the companion is Sam"), FString(Steps[1].CompanionName), FString(TEXT("Sam")));
	TestTrue(TEXT("Sam closes the squad builder"), Steps[1].bClosePage);

	TestEqual(
		TEXT("the facing is set"),
		static_cast<uint8>(Steps[2].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::FaceDirection));
	TestTrue(
		TEXT("facing south"),
		FMath::IsNearlyEqual(Steps[2].FacingYawDeg, SolidTowns::SignFacesSouthYawDeg));

	TestEqual(
		TEXT("the formation is selected"),
		static_cast<uint8>(Steps[3].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::SelectBattlePlan));
	TestEqual(TEXT("the formation is Parade"), FString(Steps[3].PlanName), FString(TEXT("Parade")));

	TestEqual(
		TEXT("sight is enabled"),
		static_cast<uint8>(Steps[4].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::EnableSight));
	TestEqual(
		TEXT("the sight is True"),
		static_cast<uint8>(Steps[4].Sight),
		static_cast<uint8>(ESolidSight::True));

	TestEqual(
		TEXT("the wait is its own step"),
		static_cast<uint8>(Steps[5].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::Pause));
	TestTrue(TEXT("the wait is three seconds"), FMath::IsNearlyEqual(Steps[5].PauseSeconds, 3.f));

	TestEqual(
		TEXT("the playshot is last"),
		static_cast<uint8>(Steps[6].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayDragongateLookTest,
	"SolidCore1.AutoPlay.DragongateLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayDragongateLookTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("five look steps"), FSolidAutoPlay::DragongateLookCount, 5);
	const FSolidAutoPlay::FStep* Steps = FSolidAutoPlay::DragongateLook;

	TestEqual(
		TEXT("portal comes first"),
		static_cast<uint8>(Steps[0].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::PortalToMarker));
	TestEqual(
		TEXT("the mark is a town"),
		static_cast<uint8>(Steps[0].MarkKind),
		static_cast<uint8>(ESolidWorldChartMarkKind::Town));
	TestEqual(TEXT("the mark is Dragongate"), FString(Steps[0].MarkName), FString(TEXT("Dragongate")));
	TestTrue(TEXT("no east or west offset"), FMath::IsNearlyEqual(Steps[0].OffsetXCm, 0.f));
	TestTrue(TEXT("four metres south"), FMath::IsNearlyEqual(Steps[0].OffsetYCm, -400.f));

	TestEqual(
		TEXT("the facing is set"),
		static_cast<uint8>(Steps[1].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::FaceDirection));
	TestTrue(
		TEXT("facing south"),
		FMath::IsNearlyEqual(Steps[1].FacingYawDeg, SolidTowns::SignFacesSouthYawDeg));

	TestEqual(
		TEXT("sight is enabled"),
		static_cast<uint8>(Steps[2].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::EnableSight));
	TestEqual(
		TEXT("the sight is True"),
		static_cast<uint8>(Steps[2].Sight),
		static_cast<uint8>(ESolidSight::True));

	TestEqual(
		TEXT("the wait is its own step"),
		static_cast<uint8>(Steps[3].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::Pause));
	TestTrue(TEXT("the wait is three seconds"), FMath::IsNearlyEqual(Steps[3].PauseSeconds, 3.f));

	TestEqual(
		TEXT("the playshot is last"),
		static_cast<uint8>(Steps[4].Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::TakePlayshot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayOpenMainMenuTest,
	"SolidCore1.AutoPlay.OpenMainMenu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayOpenMainMenuTest::RunTest(const FString& Parameters)
{
	const FSolidAutoPlay::FStep Step = FSolidAutoPlay::FStep::OpenMainMenu(TEXT("Open the main menu"));
	TestEqual(
		TEXT("the row opens the main menu"),
		static_cast<uint8>(Step.Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::OpenMainMenu));
	TestEqual(TEXT("the row keeps its name"), FString(Step.Name), FString(TEXT("Open the main menu")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlaySelectMenuItemTest,
	"SolidCore1.AutoPlay.SelectMenuItem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlaySelectMenuItemTest::RunTest(const FString& Parameters)
{
	const FSolidAutoPlay::FStep Step = FSolidAutoPlay::FStep::SelectMenuItem(TEXT("Select Credits"), 6);
	TestEqual(
		TEXT("the row selects a menu item"),
		static_cast<uint8>(Step.Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::SelectMenuItem));
	TestEqual(TEXT("the row keeps its name"), FString(Step.Name), FString(TEXT("Select Credits")));
	TestEqual(TEXT("the row presses 6"), Step.MenuNumber, 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayClickButtonTest,
	"SolidCore1.AutoPlay.ClickButton",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayClickButtonTest::RunTest(const FString& Parameters)
{
	const FSolidAutoPlay::FStep Step = FSolidAutoPlay::FStep::ClickButton(TEXT("Close credits"), TEXT("Close"));
	TestEqual(
		TEXT("the row clicks a button"),
		static_cast<uint8>(Step.Type),
		static_cast<uint8>(FSolidAutoPlay::EStepType::ClickButton));
	TestEqual(TEXT("the row keeps its name"), FString(Step.Name), FString(TEXT("Close credits")));
	TestEqual(TEXT("the row names Close"), FString(Step.ButtonText), FString(TEXT("Close")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidAutoPlayScriptFlagsTest,
	"SolidCore1.AutoPlay.ScriptFlags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidAutoPlayScriptFlagsTest::RunTest(const FString& Parameters)
{
	FSolidAutoPlay Play;
	TestFalse(TEXT("script input starts clear"), Play.IsScriptInput());
	Play.BeginScriptInput();
	Play.BeginScriptKey();
	TestTrue(TEXT("a script key is in flight"), Play.ConsumeScriptKey());
	Play.EndScriptInput();
	TestFalse(TEXT("consume clears the delayed key"), Play.ConsumeScriptKey());
	TestFalse(TEXT("script input ends"), Play.IsScriptInput());
	Play.SetScriptClickDown(true);
	TestTrue(TEXT("the simulated click is down"), Play.IsScriptClickDown());
	Play.SetScriptRightMouse(true);
	TestTrue(TEXT("the script drag holds the right button"), Play.IsScriptRightMouseHeld());
	return true;
}

#endif
