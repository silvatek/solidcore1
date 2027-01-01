#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Events/SolidEvents.h"
#include "Inventory/SolidInventory.h"
#include "Journal/SolidJournal.h"
#include "SolidStronghold.h"
#include "Company/SolidCaptain.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "SolidGameState.generated.h"

class USolidCompany;
class USolidSquad;

/**
 * Live play state. The game starts with an empty squad.
 * The game instance owns one for the play session. OpenLevel keeps this object.
 * The company owns the captain and the active stronghold. Previous strongholds stay on this object.
 * This object owns the journal.
 */
UCLASS()
class SOLIDCORE1_API USolidGameState : public UObject
{
	GENERATED_BODY()

public:
	USolidGameState();
	/**
	 * The play state's one journal. Created on first ask. OpenLevel keeps this object.
	 * Lines live on the journal. Callers ask here, then call the journal method.
	 */
	USolidJournal* GetJournal();

	int32 MaxSquadSize = 0;
	/** The squad id from the latest POST /squads. Empty until that answer arrives. */
	FString SquadId;
	/** The company id from POST /companies at session start. Empty until that answer arrives. */
	FString CompanyId;
	/** The stronghold id from POST /strongholds at session start. Empty until that answer arrives. */
	FString StrongholdId;
	/**
	 * Companion names from GET /companies/{id} when the squad builder opens.
	 * Empty until that answer arrives. bAvailableCompanionsFromProxy says the list is the one to show.
	 */
	TArray<FString> AvailableCompanions;
	bool bAvailableCompanionsFromProxy = false;
	/**
	 * Journal lines from GET /journals/{companyId} when the journal opens.
	 * Empty until that answer arrives. bJournalFromProxy says the page shows this list.
	 */
	TArray<FJournalEntry> JournalEntries;
	bool bJournalFromProxy = false;
	/** The world id from POST /worlds at session start. Empty until that answer arrives. */
	FString WorldId;
	/** Enter Relion restores the Iglin span. It starts broken. */
	bool bIglinBridgeRepaired = false;
	/**
	 * A DisableAfterMove script cannot be started once this is set.
	 * A captain move sets it: a step from the Iglin arrival, or leaving Iglin.
	 * Choosing the row does not. The spawn from none into Iglin leaves it clear.
	 */
	bool bAutoPlayDim = false;
	/** The new game has arrived in Iglin. Position samples start at that place. */
	bool bAutoPlayPlaced = false;
	/** The arrival place is stored. A later sample can count as a move. */
	bool bAutoPlayAnchorValid = false;
	FVector AutoPlayAnchor = FVector::ZeroVector;
	/** Strongholds start closed. A size unlock or EnableCave opens them. */
	bool bStrongholdsEnabled = false;
	/**
	 * Lairs an EnableLair change has opened, by id.
	 * A new game has none. The change carries the lair id. The event id does not.
	 */
	TArray<const TCHAR*, TInlineAllocator<SolidEvents::MaxEnabledLairs>> EnabledLairs;
	/**
	 * Encounter names ChooseMonsters skips. A new game has none.
	 * The Auto play can disable Iglin Bridge after the cave wake.
	 */
	TArray<const TCHAR*, TInlineAllocator<8>> DisabledEncounters;
	bool bFired[SolidEvents::MaxEvents] = {};
	/** Definition indexes, in the order the events fired. */
	TArray<int32, TInlineAllocator<SolidEvents::MaxEvents>> FiredOrder;
	/** Worn boxes and the captain's pack. Each box stores an item id. A new game starts in the starting kit. Killed by monsters clears it to Rags. */
	SolidInventory::FLoadout Inventory = SolidInventory::StartingLoadout();
	/**
	 * Indexes in the forest pile scatter the captain has picked up.
	 * A new game has none. Closing the monster message does not put those piles back.
	 */
	TArray<int32> TakenForagePiles;
	/**
	 * Highest size an event has unlocked. A new game is Meagre, the company base.
	 * A larger size unlocks every size up to it. Sizes are not skipped.
	 */
	ESolidStrongholdSize MaxStrongholdSize = ESolidStrongholdSize::Meagre;
	/**
	 * When set, a site offers only a size larger than the company stronghold.
	 * Off for the moment, so a site can offer Meagre Dungeon.
	 */
	bool bStrongholdSiteRestrictions = false;
	/** Strongholds the company moved on from, oldest first. The exterior stays. It is no longer a passage. */
	TArray<TUniquePtr<FSolidStronghold>> PreviousStrongholds;
	/**
	 * This session's furnishing catalogue. A new game copies FurnitureCatalogue.
	 * bEnabled on a row is the unlock for this session.
	 */
	TArray<SolidStrongholdFurniture::FItem> FurnishingCatalog;
	/** Set when the available plans have been seeded. A second seed leaves the company list alone. */
	bool bBattlePlansSeeded = false;

protected:
	UPROPERTY()
	TObjectPtr<USolidJournal> Journal;
};

namespace SolidEvents
{
	struct FResult
	{
		bool bFired = false;
		/** An Enable sight change ran. Sight is the mode to switch to. */
		bool bSetSight = false;
		ESolidSight Sight = ESolidSight::True;
		int32 MaxSquadSize = 0;
		bool bSetTitle = false;
		ESolidCaptainTitle CaptainTitle = ESolidCaptainTitle::Outcast;
		/** A Repair bridge change ran. */
		bool bRepairBridge = false;
		/** An Enable cave change ran. The captain enters the stronghold. */
		bool bEnterStronghold = false;
		/** A Show message change ran. MessageId names the line to show. */
		bool bShowMessage = false;
		const TCHAR* MessageId = nullptr;
		/** A ClearAllFog change ran. Every terrain point's Fog is 0. */
		bool bClearAllFog = false;
	};

	int32 SquadCount(const USolidGameState& State);
	bool IsSightEnabled(const USolidCaptain& Captain, ESolidSight Sight);

	/** True when this size is within the highest size an event has unlocked. */
	inline bool IsStrongholdSizeUnlocked(const USolidGameState& State, const ESolidStrongholdSize Size)
	{
		return static_cast<int32>(Size) <= static_cast<int32>(State.MaxStrongholdSize);
	}

	/**
	 * A new game enables Starter and leaves every other available plan off.
	 * Does nothing once that has been recorded, and does nothing while the available list is empty.
	 */
	void SeedBattlePlans(USolidGameState& State, USolidCompany& Company);

	/** True when this plan is on the company's available list. A missing name is off. */
	bool IsBattlePlanEnabled(const USolidCompany& Company, const TCHAR* Name);

	/**
	 * Put the available plans back on the keys when fewer than eight are available,
	 * then keep the plan that was active when that plan is still available.
	 * Eight or more leaves the keys as they were.
	 */
	void RestoreAssignedBattlePlans(
		USolidSquad& Squad,
		USolidGameState& State,
		const TArray<int32>& AssignedIndices,
		int32 ActiveSlot,
		bool bActive,
		uint8 HeldFormation,
		uint8 HeldSpacing);

	/** True when an EnableLair change has recorded this lair id. */
	inline bool IsLairEnabled(const USolidGameState& State, const TCHAR* Id)
	{
		if (!Id || !Id[0])
		{
			return false;
		}
		for (const TCHAR* Enabled : State.EnabledLairs)
		{
			if (Enabled && FCString::Strcmp(Enabled, Id) == 0)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Run one change. An event runs each of its changes this way.
	 * A size unlock is recorded on the company. No shipped event carries one yet.
	 * Title, town, and sight flags write on the captain.
	 */
	void ApplyChange(
		USolidGameState& State,
		USolidCaptain& Captain,
		const FChange& Change,
		FResult& Result);

	/**
	 * The captain is now on TownId (INDEX_NONE when the cell is not numbered).
	 * A change of town fires every unfired EnterTown event whose parameter matches.
	 */
	FResult NotifyOccupiedTown(
		USolidGameState& State,
		USolidCaptain& Captain,
		int32 TownId,
		const FSolidWorldTime::FStamp& When = FSolidWorldTime::FStamp());

	/**
	 * The captain closed the message named by MessageId.
	 * Fires every unfired MessageClosed event for that id whose requirements are met.
	 */
	FResult NotifyMessageClosed(
		USolidGameState& State,
		USolidCaptain& Captain,
		const TCHAR* MessageId,
		const FSolidWorldTime::FStamp& When = FSolidWorldTime::FStamp());

	/**
	 * The captain died in a fight.
	 * Fires every unfired CaptainDeath event whose requirements are met.
	 * A second call does nothing.
	 */
	FResult NotifyCaptainKilled(
		USolidGameState& State,
		USolidCaptain& Captain,
		const FSolidWorldTime::FStamp& When = FSolidWorldTime::FStamp());

	/** Fires Game start once. Enables Starter and sets the title to Orphan. */
	FResult NotifyGameStart(
		USolidGameState& State,
		USolidCaptain& Captain,
		const FSolidWorldTime::FStamp& When = FSolidWorldTime::FStamp());

	/**
	 * Record one event as already fired, including its journal line and changes,
	 * even when its requirements have not fired. A second call does nothing.
	 */
	FResult MarkComplete(
		USolidGameState& State,
		USolidCaptain& Captain,
		const TCHAR* EventId,
		const FSolidWorldTime::FStamp& When = FSolidWorldTime::FStamp());
}
