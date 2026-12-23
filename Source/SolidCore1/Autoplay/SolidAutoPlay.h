#pragma once

#include "CoreMinimal.h"
#include "Inventory/SolidInventory.h"
#include "Sight/SolidSight.h"
#include "Strongholds/SolidStronghold.h"
#include "Terrain/SolidWorldChartMark.h"

class USolidGameState;
class USolidSquad;
class ASolidGameMode;
class ASolidCharacter;

namespace SolidStorage
{
	struct FContainer;
}

namespace SolidStrongholdGrid
{
	struct FCell;
}

/**
 * Runs a named autoplay script. The game instance keeps this object,
 * so a level load keeps the same script.
 * Step implementations drive the game through simulated player input wherever
 * that can be done. That is the default, so a script can uncover bugs the same
 * way play does. A step may set state directly only when player input cannot
 * reach that result.
 */
class FSolidAutoPlay
{
public:
	/** What a script row does. The fields on that row are the ones this type reads. */
	enum class EStepType : uint8
	{
		WalkTo,
		MoveTo,
		CloseMessage,
		CraftItem,
		EquipItem,
		DisableEncounter,
		ExitStronghold,
		EnterLair,
		ExitLair,
		WakeInStronghold,
		SelectBattlePlan,
		AimRaven,
		ChooseStronghold,
		BuildSquad,
		PortalToMarker,
		Pause,
		EnableSight,
		FaceDirection,
		TakePlayshot,
		OpenMainMenu,
		SelectMenuItem,
		ClickButton,
		CancelPanel,
		ToggleArrange,
		OpenFurnishings,
		ClickFurnishingRow,
		PlaceFurnishing,
		SelectFurniturePiece,
		TurnFurniture,
		MoveFurniture,
		DragFurnishing,
		AddJournalRecord,
		Custom,
	};

	/** The route a WalkTo or MoveTo row follows. */
	enum class EWalk : uint8
	{
		/** The row names a chart mark. The chart's copy of that mark is the place. */
		Marker,
		Hexes,
		Lair,
	};

	/** A hold on a message, the inventory page, a camera aim, or a battle plan. */
	static constexpr float DefaultPauseSeconds = 1.f;
	/** A CloseMessage row waits this long after the message is showing. */
	static constexpr float MessagePauseSeconds = DefaultPauseSeconds;

	/**
	 * One row of the opening script.
	 * WalkTo, MoveTo, CloseMessage, CraftItem, EquipItem, DisableEncounter, ExitStronghold,
	 * EnterLair, ExitLair, WakeInStronghold, SelectBattlePlan, AimRaven,
	 * ChooseStronghold, BuildSquad, PortalToMarker, Pause, EnableSight,
	 * FaceDirection, TakePlayshot, OpenMainMenu, SelectMenuItem, ClickButton, CancelPanel,
	 * ToggleArrange, OpenFurnishings, ClickFurnishingRow, PlaceFurnishing,
	 * SelectFurniturePiece, TurnFurniture, MoveFurniture, DragFurnishing, AddJournalRecord, and Custom build one.
	 * A later helper fills the one field that row also reads.
	 */
	struct FStep
	{
		EStepType Type = EStepType::Custom;
		const TCHAR* Name = TEXT("");
		EWalk Walk = EWalk::Hexes;
		const SolidStrongholdGrid::FCell* Cells = nullptr;
		int32 CellCount = 0;
		const TCHAR* ItemId = nullptr;
		SolidInventory::ESlot Slot = SolidInventory::ESlot::MainHand;
		const TCHAR* EncounterName = nullptr;
		/** Eight hex digits. EnterLair, ExitLair, and a lair walk read this. */
		const TCHAR* LairId = nullptr;
		/** The Iglin Tunnels Entrance or Exit. */
		TCHAR EndMarker = 0;
		/** True when this row closes the inventory page. */
		bool bClosePage = false;
		const TCHAR* MessageId = nullptr;
		/** Seconds to wait before this row advances. ClosePage waits, then closes. */
		float PauseSeconds = 0.f;
		/** Assigned battle plan name. SelectBattlePlan reads this. */
		const TCHAR* PlanName = nullptr;
		/** Raven look, degrees. Negative looks down. */
		float PitchDeg = 0.f;
		/** Raven boom length, centimetres. */
		float ArmCm = 0.f;
		/** Added to the walk yaw. Zero looks along the movement. */
		float YawOffsetDeg = 0.f;
		/** Which custom row this is. The custom switch matches it. */
		int32 CustomId = INDEX_NONE;
		/** Site size. ChooseStronghold reads this. */
		ESolidStrongholdSize StrongholdSize = ESolidStrongholdSize::Meagre;
		/** Built type. ChooseStronghold reads this. */
		ESolidStrongholdType StrongholdType = ESolidStrongholdType::Dungeon;
		/** Company companion name. BuildSquad reads this. */
		const TCHAR* CompanionName = nullptr;
		/** Kind of the chart mark this walk goes to. WalkToMarker sets it. */
		ESolidWorldChartMarkKind MarkKind = ESolidWorldChartMarkKind::Town;
		/** Name of that mark. The chart's mark of this kind and name supplies the place. */
		const TCHAR* MarkName = nullptr;
		/** Added to the mark, in centimetres. South is negative Y. PortalToMarker reads these. */
		float OffsetXCm = 0.f;
		float OffsetYCm = 0.f;
		/** Sight mode. EnableSight reads this. */
		ESolidSight Sight = ESolidSight::True;
		/** Absolute facing, degrees. FaceDirection reads this. */
		float FacingYawDeg = 0.f;
		/** Menu row, 1 through 8. SelectMenuItem presses that number. */
		int32 MenuNumber = 0;
		/** Button label. ClickButton reads this. */
		const TCHAR* ButtonText = nullptr;
		/** Journal line. AddJournalRecord reads this. */
		const TCHAR* RecordText = nullptr;

		/** A walk to the chart mark of this kind and name. Summary is the row label. */
		static constexpr FStep WalkToMarker(
			const TCHAR* Summary,
			const ESolidWorldChartMarkKind Kind,
			const TCHAR* Name)
		{
			FStep Step;
			Step.Type = EStepType::WalkTo;
			Step.Name = Summary;
			Step.Walk = EWalk::Marker;
			Step.MarkKind = Kind;
			Step.MarkName = Name;
			return Step;
		}

		/** An interior move along stronghold hexes. */
		static constexpr FStep MoveTo(
			const TCHAR* InName,
			const SolidStrongholdGrid::FCell* InCells,
			const int32 InCount)
		{
			FStep Step;
			Step.Type = EStepType::MoveTo;
			Step.Name = InName;
			Step.Walk = EWalk::Hexes;
			Step.Cells = InCells;
			Step.CellCount = InCount;
			return Step;
		}

		/** An interior lair move. */
		static constexpr FStep MoveTo(
			const TCHAR* InName,
			const EWalk InWalk,
			const TCHAR* InLairId,
			const TCHAR InEnd)
		{
			FStep Step;
			Step.Type = EStepType::MoveTo;
			Step.Name = InName;
			Step.Walk = InWalk;
			Step.LairId = InLairId;
			Step.EndMarker = InEnd;
			return Step;
		}

		static constexpr FStep CloseMessage(const TCHAR* InName, const TCHAR* InMessageId)
		{
			FStep Step;
			Step.Type = EStepType::CloseMessage;
			Step.Name = InName;
			Step.MessageId = InMessageId;
			Step.PauseSeconds = MessagePauseSeconds;
			return Step;
		}

		static constexpr FStep CraftItem(const TCHAR* InName, const TCHAR* InItemId)
		{
			FStep Step;
			Step.Type = EStepType::CraftItem;
			Step.Name = InName;
			Step.ItemId = InItemId;
			return Step;
		}

		static constexpr FStep EquipItem(
			const TCHAR* InName,
			const TCHAR* InItemId,
			const SolidInventory::ESlot InSlot)
		{
			FStep Step;
			Step.Type = EStepType::EquipItem;
			Step.Name = InName;
			Step.ItemId = InItemId;
			Step.Slot = InSlot;
			return Step;
		}

		static constexpr FStep DisableEncounter(const TCHAR* InName, const TCHAR* InEncounterName)
		{
			FStep Step;
			Step.Type = EStepType::DisableEncounter;
			Step.Name = InName;
			Step.EncounterName = InEncounterName;
			return Step;
		}

		static constexpr FStep ExitStronghold(const TCHAR* InName)
		{
			FStep Step;
			Step.Type = EStepType::ExitStronghold;
			Step.Name = InName;
			return Step;
		}

		/** Click that lair's mouth on the grass. InEnd is the Iglin Tunnels Entrance or Exit. */
		static constexpr FStep EnterLair(const TCHAR* InName, const TCHAR* InLairId, const TCHAR InEnd)
		{
			FStep Step;
			Step.Type = EStepType::EnterLair;
			Step.Name = InName;
			Step.LairId = InLairId;
			Step.EndMarker = InEnd;
			return Step;
		}

		/** Click that mouth inside the lair. InEnd is the Iglin Tunnels Entrance or Exit. */
		static constexpr FStep ExitLair(const TCHAR* InName, const TCHAR* InLairId, const TCHAR InEnd)
		{
			FStep Step;
			Step.Type = EStepType::ExitLair;
			Step.Name = InName;
			Step.LairId = InLairId;
			Step.EndMarker = InEnd;
			return Step;
		}

		static constexpr FStep WakeInStronghold(const TCHAR* InName)
		{
			FStep Step;
			Step.Type = EStepType::WakeInStronghold;
			Step.Name = InName;
			return Step;
		}

		static constexpr FStep SelectBattlePlan(const TCHAR* InName, const TCHAR* InPlanName)
		{
			FStep Step;
			Step.Type = EStepType::SelectBattlePlan;
			Step.Name = InName;
			Step.PlanName = InPlanName;
			Step.PauseSeconds = DefaultPauseSeconds;
			return Step;
		}

		/** Pitch and boom for raven sight. Yaw stays behind the walk. */
		static constexpr FStep AimRaven(const TCHAR* InName, const float InPitchDeg, const float InArmCm)
		{
			FStep Step;
			Step.Type = EStepType::AimRaven;
			Step.Name = InName;
			Step.PitchDeg = InPitchDeg;
			Step.ArmCm = InArmCm;
			Step.PauseSeconds = DefaultPauseSeconds;
			return Step;
		}

		static constexpr FStep ChooseStronghold(
			const TCHAR* InName,
			const ESolidStrongholdSize InSize,
			const ESolidStrongholdType InType)
		{
			FStep Step;
			Step.Type = EStepType::ChooseStronghold;
			Step.Name = InName;
			Step.StrongholdSize = InSize;
			Step.StrongholdType = InType;
			Step.PauseSeconds = DefaultPauseSeconds;
			return Step;
		}

		static constexpr FStep BuildSquad(const TCHAR* InName, const TCHAR* InCompanionName)
		{
			FStep Step;
			Step.Type = EStepType::BuildSquad;
			Step.Name = InName;
			Step.CompanionName = InCompanionName;
			Step.PauseSeconds = DefaultPauseSeconds;
			return Step;
		}

		static constexpr FStep Custom(const TCHAR* InName, const int32 InCustomId)
		{
			FStep Step;
			Step.Type = EStepType::Custom;
			Step.Name = InName;
			Step.CustomId = InCustomId;
			return Step;
		}

		constexpr FStep ClosePage() const
		{
			FStep Step = *this;
			Step.bClosePage = true;
			if (Step.PauseSeconds <= 0.f)
			{
				Step.PauseSeconds = DefaultPauseSeconds;
			}
			return Step;
		}

		constexpr FStep Pause(const float Seconds) const
		{
			FStep Step = *this;
			Step.PauseSeconds = Seconds;
			return Step;
		}

		/** A portal to the chart mark of this kind and name, then the X and Y offsets. */
		static constexpr FStep PortalToMarker(
			const TCHAR* Summary,
			const ESolidWorldChartMarkKind Kind,
			const TCHAR* Name,
			const float OffsetXCm,
			const float OffsetYCm)
		{
			FStep Step;
			Step.Type = EStepType::PortalToMarker;
			Step.Name = Summary;
			Step.MarkKind = Kind;
			Step.MarkName = Name;
			Step.OffsetXCm = OffsetXCm;
			Step.OffsetYCm = OffsetYCm;
			return Step;
		}

		/** A wait, then the next row. Name is the row label. */
		static constexpr FStep Pause(const float Seconds, const TCHAR* Name)
		{
			FStep Step;
			Step.Type = EStepType::Pause;
			Step.Name = Name;
			Step.PauseSeconds = Seconds;
			return Step;
		}

		static constexpr FStep EnableSight(const TCHAR* Summary, const ESolidSight Sight)
		{
			FStep Step;
			Step.Type = EStepType::EnableSight;
			Step.Name = Summary;
			Step.Sight = Sight;
			return Step;
		}

		static constexpr FStep FaceDirection(const TCHAR* Summary, const float YawDeg)
		{
			FStep Step;
			Step.Type = EStepType::FaceDirection;
			Step.Name = Summary;
			Step.FacingYawDeg = YawDeg;
			return Step;
		}

		static constexpr FStep TakePlayshot(const TCHAR* Summary)
		{
			FStep Step;
			Step.Type = EStepType::TakePlayshot;
			Step.Name = Summary;
			return Step;
		}

		/** Opens the furnishings panel. */
		static constexpr FStep OpenFurnishings(const TCHAR* Summary)
		{
			FStep Step;
			Step.Type = EStepType::OpenFurnishings;
			Step.Name = Summary;
			return Step;
		}

		/** Clicks that catalogue row. The first row is 1. */
		static constexpr FStep ClickFurnishingRow(const TCHAR* Summary, const int32 Number)
		{
			FStep Step;
			Step.Type = EStepType::ClickFurnishingRow;
			Step.Name = Summary;
			Step.MenuNumber = Number;
			return Step;
		}

		/** Clicks floor hexes until the held piece is down. */
		static constexpr FStep PlaceFurnishing(const TCHAR* Summary)
		{
			FStep Step;
			Step.Type = EStepType::PlaceFurnishing;
			Step.Name = Summary;
			return Step;
		}

		/** Finds a piece of that catalogue type and clicks the cell it is in. */
		static constexpr FStep SelectFurniturePiece(const TCHAR* Summary, const TCHAR* Type)
		{
			FStep Step;
			Step.Type = EStepType::SelectFurniturePiece;
			Step.Name = Summary;
			Step.ItemId = Type;
			return Step;
		}

		/** Clicks a free cell that many hexes from the held piece, then puts it down. */
		static constexpr FStep MoveFurniture(const TCHAR* Summary, const int32 Hexes)
		{
			FStep Step;
			Step.Type = EStepType::MoveFurniture;
			Step.Name = Summary;
			Step.MenuNumber = Hexes;
			return Step;
		}

		/** Drags that catalogue type onto a free hex. */
		static constexpr FStep DragFurnishing(const TCHAR* Summary, const TCHAR* Type)
		{
			FStep Step;
			Step.Type = EStepType::DragFurnishing;
			Step.Name = Summary;
			Step.ItemId = Type;
			return Step;
		}

		/** Presses Q. The held piece turns 60 degrees. */
		static constexpr FStep TurnFurniture(const TCHAR* Summary)
		{
			FStep Step;
			Step.Type = EStepType::TurnFurniture;
			Step.Name = Summary;
			return Step;
		}

		/** Presses backslash. The row advances once arrange mode changes. */
		static constexpr FStep ToggleArrange(const TCHAR* Summary)
		{
			FStep Step;
			Step.Type = EStepType::ToggleArrange;
			Step.Name = Summary;
			return Step;
		}

		/** Presses F10. The row advances once the main menu is open. */
		static constexpr FStep OpenMainMenu(const TCHAR* Summary)
		{
			FStep Step;
			Step.Type = EStepType::OpenMainMenu;
			Step.Name = Summary;
			return Step;
		}

		/** Presses that number. The row advances once the main menu has closed. */
		static constexpr FStep SelectMenuItem(const TCHAR* Summary, const int32 Number)
		{
			FStep Step;
			Step.Type = EStepType::SelectMenuItem;
			Step.Name = Summary;
			Step.MenuNumber = Number;
			return Step;
		}

		/** Presses the button with this label on the current UI panel. */
		static constexpr FStep ClickButton(const TCHAR* Summary, const TCHAR* Label)
		{
			FStep Step;
			Step.Type = EStepType::ClickButton;
			Step.Name = Summary;
			Step.ButtonText = Label;
			return Step;
		}

		/** Presses Esc. The row advances once the UI manager has taken the panel down. */
		static constexpr FStep CancelPanel(const TCHAR* Summary)
		{
			FStep Step;
			Step.Type = EStepType::CancelPanel;
			Step.Name = Summary;
			return Step;
		}

		/** Writes one journal line. The row advances once that line is stored. */
		static constexpr FStep AddJournalRecord(const TCHAR* Summary, const TCHAR* Text)
		{
			FStep Step;
			Step.Type = EStepType::AddJournalRecord;
			Step.Name = Summary;
			Step.RecordText = Text;
			return Step;
		}
	};

	/**
	 * One named script. Steps is that list.
	 * bOnMenu puts the name on the F10 menu. bDisableAfterMove refuses a later start once the captain has moved.
	 */
	struct FScript
	{
		const TCHAR* Name = TEXT("");
		const FStep* Steps = nullptr;
		int32 StepCount = 0;
		bool bOnMenu = false;
		bool bDisableAfterMove = false;
	};

	/** Named scripts. The runner still walks Script, which is Full-playthrough. */
	static const FScript Scripts[];
	static constexpr int32 ScriptsCount = 10;

	/** Full-playthrough's steps, in order. */
	static const FStep Script[];
	static constexpr int32 ScriptCount = 31;

	/** Companion parade's steps, in order. */
	static const FStep Parade[];
	static constexpr int32 ParadeCount = 7;

	/**
	 * Squad builder's steps, in order.
	 * The captain portals to Dragongate, places Sam, and the picture is taken while that page is open.
	 */
	static const FStep SquadBuilder[];
	static constexpr int32 SquadBuilderCount = 4;

	/**
	 * Dragongate look's steps, in order.
	 * The captain stands 7 m south of the Dragongate mark and looks south, at the place 10 m south.
	 */
	static const FStep DragongateLook[];
	static constexpr int32 DragongateLookCount = 5;

	/** Playshot's steps, in order. A wait, then the same capture as Alt-P. */
	static const FStep Playshot[];
	static constexpr int32 PlayshotCount = 2;

	/**
	 * Cave-stop's steps, in order.
	 * A new company walks to Iglin Bridge, which opens the cave, then the picture is taken there.
	 */
	static const FStep CaveStop[];
	static constexpr int32 CaveStopCount = 4;

	/**
	 * Stronghold-resume's steps, in order.
	 * The company is already saved in the stronghold. The picture waits until that interior places the captain.
	 */
	static const FStep StrongholdResume[];
	static constexpr int32 StrongholdResumeCount = 3;

	/**
	 * MenuTest's steps, in order.
	 * Opens the main menu, pictures it, chooses Credits, pictures that panel, and closes it.
	 * Then opens Use portal, pictures the destination list, and cancels it.
	 * Then writes two journal lines, opens the journal, pictures it, and cancels it.
	 */
	static const FStep MenuTest[];
	static constexpr int32 MenuTestCount = 21;

	/**
	 * Exit click's steps, in order.
	 * Opens Exit Game and presses Cancel with a Slate mouse press, then the captain's click poll.
	 */
	static const FStep ExitClick[];
	static constexpr int32 ExitClickCount = 5;

	/**
	 * Furniture management's steps, in order.
	 * A new company portals to Dragongate, builds an Imperious Tower, wakes on the first floor, opens furnishings, pictures the panel, selects the chest, pictures that, and closes it.
	 */
	static const FStep Furniture[];
	static constexpr int32 FurnitureCount = 13;

	/** High behind the squad. AimRaven at Kanfold uses these. */
	static constexpr float HighTrailPitchDeg = -48.f;
	static constexpr float HighTrailArmCm = 2200.f;

	/** The F10 row and the HUD line. */
	static const TCHAR* Label() { return TEXT("Auto play"); }

	/** No progress toward the current point for this long stops the script. */
	static constexpr float StallSeconds = 4.f;

	/** Close enough to a point to take the next one, in centimetres. */
	static constexpr float ArriveCm = 200.f;

	/**
	 * A later place this far from the Iglin arrival is a move, in centimetres.
	 * The arrival place is the only one that is not.
	 */
	static constexpr float MovedCm = 1.f;

	/**
	 * One stick and one pitch become a torch in the pack. The leftovers go back to the chest.
	 * The sword, the boots, the coins, and the body are left alone.
	 */
	static bool CraftTorch(SolidInventory::FLoadout& Loadout, SolidStorage::FContainer& Chest);
	/**
	 * Open cells from one cell to another on this lair's plan, including both.
	 * The shipped plan is the Iglin tunnels. An unknown id has no path.
	 */
	static bool LairCells(const TCHAR* LairId, FIntPoint From, FIntPoint To, TArray<FIntPoint>& OutCells);
	/** The same path between the Iglin Tunnels Entrance and Exit. */
	static bool LairCells(const TCHAR* LairId, TCHAR FromEnd, TCHAR ToEnd, TArray<FIntPoint>& OutCells);

	/**
	 * Yaw that looks along Movement, then adds the AimRaven offset.
	 * False when Movement is zero; OutYaw stays.
	 */
	static bool TrailYawDeg(const FVector2D& Movement, float YawOffsetDeg, float& OutYaw);

	/** The assigned key for that plan name. INDEX_NONE when it is not on a key. */
	static int32 BattlePlanSlot(const USolidSquad& Squad, const TCHAR* PlanName);

	/** Move that item from a worn box, the pack, or the chest into the worn slot. */
	static bool EquipItem(
		SolidInventory::FLoadout& Loadout,
		SolidStorage::FContainer* Chest,
		const TCHAR* ItemId,
		SolidInventory::ESlot Slot);

	/**
	 * True while Full-playthrough can be started.
	 * The dim flag clears a DisableAfterMove script.
	 */
	static bool CanStart(const USolidGameState& State);
	/** True while that script can be started. A script without DisableAfterMove stays available. */
	static bool CanStart(const USolidGameState& State, int32 ScriptIndex);

	/** Starts Full-playthrough at the first step. A later start waits on a move, not on this call. */
	void Start(USolidGameState& State);
	/** Starts that script at its first step. An unknown index starts Full-playthrough. */
	void Start(USolidGameState& State, int32 ScriptIndex);
	/** The name on -Autoplay=. False when the switch is absent. */
	static bool LaunchName(const TCHAR* CommandLine, FString& OutName);
	/** The script with that name. INDEX_NONE when none matches. */
	static int32 FindScript(const TCHAR* Name);
	/** The script Start selected. */
	const TCHAR* RunningName() const;
	/**
	 * -Autoplay= has already been read. OpenLevel keeps this object, so a later map does not start again.
	 */
	bool HasHandledLaunch() const { return bLaunchHandled; }
	/**
	 * Reads the launch once. Starts that script. The script stopping requests a quit.
	 * A second call leaves the running script alone. An unknown index is remembered and does not start.
	 */
	bool BeginLaunch(USolidGameState& State, int32 ScriptIndex);
	/** Asks the game to quit. Another caller can ask too. A hold keeps the game up until that hold is cleared. */
	void RequestQuit();
	/** True when a quit has been requested and no hold is set. */
	bool ShouldQuit() const { return bQuitRequested && !bHoldQuitForPlayshot; }
	/** The quit has been asked for. */
	void ClearQuit();
	/** A playshot is outstanding. Another hold can be added in ShouldQuit. */
	void HoldQuitUntilPlayshotWritten();
	/** The playshot file has been written. */
	void ReleaseQuitHold();
	/** The HUD line goes. The dim flag stays set. Reason is written to the log. */
	void Stop(const TCHAR* Reason = nullptr);
	bool IsRunning() const { return bRunning; }

	/** Set while a simulated key, look, or click is in flight. Hardware input stays ignored. */
	void BeginScriptInput() { bScriptInput = true; }
	void EndScriptInput() { bScriptInput = false; }
	bool IsScriptInput() const { return bScriptInput; }
	/** A script key whose handler can run after the simulated key returns. */
	void BeginScriptKey() { bScriptKey = true; }
	/** True when a script key is in flight. Clears the delayed script-key flag. */
	bool ConsumeScriptKey();
	/** Left button held by a simulated click, for the click poll in that same call. */
	void SetScriptClickDown(bool bDown) { bScriptClickDown = bDown; }
	bool IsScriptClickDown() const { return bScriptClickDown; }
	/** Right button held by a script drag. Released when that drag stops. */
	void SetScriptRightMouse(bool bHeld) { bScriptRightMouse = bHeld; }
	bool IsScriptRightMouseHeld() const { return bScriptRightMouse; }
	/**
	 * One frame of a key. A mapped key, such as W, runs the mapping's modifiers and the bound handler.
	 * Any other key presses and releases that key. Hardware input stays ignored while the script runs.
	 */
	void SimulateKey(ASolidCharacter& Captain, FKey Key);
	/** Move the pointer and press the left button. The click handler runs. */
	void SimulateLeftClick(ASolidCharacter& Captain, float ScreenX, float ScreenY);
	/**
	 * One step of a right-button drag toward this yaw. Pitch comes level.
	 * MaxDegrees caps each axis this frame, so the turn sweeps.
	 * The button stays down until the view arrives, or until ReleaseRightMouse.
	 */
	void DragRightMouse(ASolidCharacter& Captain, float YawDegrees, float MaxDegrees);
	/** Lets the right button up after a script drag. */
	void ReleaseRightMouse(ASolidCharacter& Captain);

	/**
	 * One frame. The captain's tick calls this on the live game mode.
	 * The battle's death can load the cave before a later frame.
	 */
	void Tick(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain);

	/**
	 * One place of the captain. Samples start once the new game has arrived in Iglin.
	 * A later place farther than MovedCm sets the dim flag. A running script is left running.
	 */
	void NoteCaptainPlace(USolidGameState& State, const FVector& Location);

private:
	/** The script Start selected. Full-playthrough until then. */
	const FScript& Running() const;
	/** Moves to the next row of the running script. The list ending stops the script. Reason is written to the log. */
	void Advance(const TCHAR* Reason = nullptr);
	/** Logs the current row once. A later row logs again. */
	void NoteStepStart();
	/** Logs a wait reason once, and again when the reason changes. */
	void NoteWait(const TCHAR* Reason);
	/** Logs the row NoteStepStart logged. A second call logs nothing. */
	void NoteStepEnd();
	void ResetWalk();
	void NoteDistance(float DeltaSeconds, float DistanceCm);
	bool BuildWalk(const ASolidGameMode& Mode, const FVector& CaptainLocation, const FStep& Step);
	bool BuildHexWalk(const ASolidGameMode& Mode, const SolidStrongholdGrid::FCell* Cells, int32 Count);
	bool BuildLairWalk(const ASolidGameMode& Mode, const FVector& CaptainLocation, const FStep& Step);
	/**
	 * Steps along Points. True when OutTarget is the point to steer toward.
	 * bOutFinished is set once the last point is within arrival and the stall clock is clear.
	 */
	bool FollowPoints(
		float DeltaSeconds,
		const FVector2D& Here,
		FVector2D& OutTarget,
		bool& bOutFinished,
		float ArriveRadiusCm = ArriveCm);
	/** True while true sight is dragging the view and holding W. Raven sight walks toward the point. */
	bool Steer(
		float DeltaSeconds,
		ASolidCharacter& Captain,
		const FVector2D& Target,
		bool bLast,
		float ArriveRadiusCm = ArriveCm);
	bool TickCurrent(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickWalkTo(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	/** True while true sight is dragging the view and holding W. */
	bool TickWalk(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickHexWalk(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickWalkLair(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickEnterLair(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickExitLair(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	void TickCustom(const FStep& Step);
	void TickWakeInStronghold(const ASolidGameMode& Mode);
	bool TickCraftItem(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickEquipItem(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	void TickDisableEncounter(ASolidGameMode& Mode, const FStep& Step);
	bool TickExit(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain);
	bool TickCloseMessage(float DeltaSeconds, ASolidCharacter& Captain, const FStep& Step);
	bool TickSelectBattlePlan(float DeltaSeconds, ASolidGameMode& Mode, const FStep& Step);
	bool TickAimRaven(float DeltaSeconds, const FStep& Step);
	void ApplyAimRaven(float DeltaSeconds, ASolidCharacter& Captain);
	bool TickChooseStronghold(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickBuildSquad(float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickPortal(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickPause(float DeltaSeconds, const FStep& Step);
	bool TickEnableSight(ASolidCharacter& Captain, const FStep& Step);
	bool TickFaceDirection(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickTakePlayshot(ASolidCharacter& Captain);
	bool TickOpenMainMenu(ASolidGameMode& Mode, ASolidCharacter& Captain);
	bool TickToggleArrange(ASolidGameMode& Mode, ASolidCharacter& Captain);
	bool TickClickFurnishingRow(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickPlaceFurnishing(ASolidGameMode& Mode, ASolidCharacter& Captain);
	bool TickSelectFurniturePiece(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickTurnFurniture(ASolidGameMode& Mode, ASolidCharacter& Captain);
	bool TickMoveFurniture(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickDragFurnishing(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickSelectMenuItem(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickClickButton(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step);
	bool TickCancelPanel(ASolidGameMode& Mode, ASolidCharacter& Captain);
	void TickAddJournalRecord(ASolidGameMode& Mode, const FStep& Step);
	bool ClickMouth(ASolidGameMode& Mode, ASolidCharacter& Captain);

	bool bRunning = false;
	/** -Autoplay= has been read. A later map load must not start the script again. */
	bool bLaunchHandled = false;
	/** BeginLaunch sets this. Stop then requests the quit. A menu start leaves it clear. */
	bool bQuitOnStop = false;
	/** Set by RequestQuit. ClearQuit clears it once the game has been asked to leave. */
	bool bQuitRequested = false;
	bool bHoldQuitForPlayshot = false;
	/** Index into Scripts. The menu starts Full-playthrough. */
	int32 RunningScript = 0;
	int32 StepIndex = 0;
	/** Next floor hex an arrange click tries. */
	int32 FurnishingHex = 0;
	/** Q has been pressed for the current TurnFurniture row. */
	bool bTurnKeySent = false;
	/** Held facing when that Q press went out. */
	float TurnBeforeDeg = 0.f;
	/** 0 press the row, 1 move to the hex, 2 release. */
	int32 DragPhase = 0;
	/** Row whose start has been logged. INDEX_NONE after its end is logged. */
	int32 LoggedStep = INDEX_NONE;
	/** Last wait reason logged for the current walk. */
	const TCHAR* WaitReason = nullptr;
	bool bWalkReady = false;
	/** The inventory page is open, so the next tick crafts. */
	bool bPageOpen = false;
	int32 PointIndex = 0;
	TArray<FVector2D> Points;
	float BestDistanceCm = 0.f;
	bool bHasBestDistance = false;
	float StallAccumulated = 0.f;
	/** Time the matching message has been showing on a CloseMessage row. */
	float WaitAccumulated = 0.f;
	/** AimRaven set these. Later ticks keep that look behind the walk. */
	bool bAimRavenHeld = false;
	float RavenPitchDeg = 0.f;
	float RavenArmCm = 0.f;
	float RavenYawOffsetDeg = 0.f;
	/** Set while a simulated key, look, or click is in flight. */
	bool bScriptInput = false;
	/** A script key whose handler can run after the simulated key returns. */
	bool bScriptKey = false;
	/** Left button held by a simulated click. */
	bool bScriptClickDown = false;
	/** Right button held by a script drag. */
	bool bScriptRightMouse = false;
};
