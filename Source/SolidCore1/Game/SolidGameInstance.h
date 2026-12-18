#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Playthrough/SolidAutoPlaythrough.h"
#include "SolidTravelSession.h"
#include "SolidWorldTime.h"
#include "SolidGameInstance.generated.h"

class USolidCompany;
class USolidGameState;

/** One row on the select-company page, from GET /companies. */
struct FSolidCompanyChoice
{
	FString Id;
	FString WorldId;
	FString StrongholdId;
	FString CompanyName;
	FString PlayerTitle;
	FString CaptainLocation;
	FString Modified;
};

/** One select-company row. An action row is Start new company or Quit. */
struct FSolidCompanyListRow
{
	bool bAction = false;
	FString Action;
	FString CompanyName;
	FString PlayerTitle;
	FString CaptainLocation;
	FString Modified;
};

/** Holds the captain's trip across the open world and a closed visit. Owns the company and the play state. */
UCLASS()
class SOLIDCORE1_API USolidGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	/** A play session. Not called again when the cave reloads this process. */
	virtual void OnStart() override;

	/**
	 * The play session's one company. Created on first ask with the starter catalog
	 * and the Meagre Dungeon. OpenLevel keeps this object.
	 */
	USolidCompany* GetCompany();

	/**
	 * The play session's one play state. Created on first ask. OpenLevel keeps this object.
	 * Inventory, journal, events, and previous strongholds live here.
	 */
	USolidGameState* GetConfiguration();

	/**
	 * Ask the squad proxy for a new squad id for the stored company.
	 * Squads are ephemeral, created and destroyed as needed. Companies are the persistent entities.
	 * A squad exists in the open world. Entering the stronghold disbands it, and leaving creates the next one.
	 * The body carries that company id. The answer is logged and stored on the play state.
	 */
	void RequestSquad();

	/** Mark the current squad disbanded. The file stays. The company no longer points at it. */
	void DisbandSquad();

	/** Ask the squad proxy for the starting stronghold. A company is requested once that id arrives. */
	void RequestStronghold();

	/**
	 * Ask the squad proxy for a new company id for the stored world and stronghold.
	 * The answer is logged and stored on the play state.
	 * A squad for that company is requested once the id arrives.
	 */
	void RequestCompany();

	/** Add a companion name to the stored company. */
	void AddCompanyCompanion(const FString& Name);

	/** Load the stored company's companion names for the squad builder. */
	void RequestCompanyCompanions();

	/** Send the changed company fields. Body is the JSON object of those fields. */
	void PatchCompany(const FString& Body);

	/** Send the changed stronghold fields. Body is the JSON object of those fields. */
	void PatchStronghold(const FString& Body);

	/** Post one journal entry for the stored company. */
	void PostJournalEntry(const FString& Body);

	/** Load the stored company's journal for the journal page. */
	void RequestJournal();

	/**
	 * Ask the squad proxy for a new world id. The answer is logged and stored on the play state.
	 * A stronghold is requested once the id arrives.
	 */
	void RequestWorld();

	/** The id on -Company=. False when the switch is absent. */
	static bool LaunchCompanyId(const TCHAR* CommandLine, FString& OutId);

	/** The JSON posted for a new squad. It carries the company id and the captain coordinates. */
	static FString SquadRecordBody(const FString& CompanyId, const FVector& Location);

	/**
	 * Squad coordinates are a world place unless the company says the captain is in the stronghold.
	 * Stronghold, World, and Lair are the company captainLocation values.
	 */
	static bool SquadCoordinatesApply(const FString& CaptainLocation);

	/** Remember where the captain is and send that on the company. */
	void RecordCaptainLocation(const TCHAR* Place);

	/** The select-company page is up. A world is not requested until the player chooses. */
	bool IsCompanyChoiceOpen() const { return bCompanyChoiceOpen; }

	/** The copied squad's place has not arrived, so the start-town move waits. */
	bool IsAwaitingSquadPlace() const { return bAwaitingSquadPlace; }

	/** The copied squad has arrived, or this start does not wait for one. */
	void ClearSquadPlaceWait() { bAwaitingSquadPlace = false; }
	/** The copied squad named a place. The company stands there instead of the start town. */
	bool HasSquadPlace() const { return bHasSquadPlace; }
	FVector GetSquadPlace() const { return SquadPlace; }

	/** The six newest companies, then Start new company, then Quit. */
	int32 CompanyChoiceCount() const;
	/** Companies plus the two action rows. */
	static int32 CompanyChoiceCountFor(int32 Companies) { return Companies + 2; }
	/** Index of Start new company when that many companies are listed. */
	static int32 StartNewCompanyChoice(int32 Companies) { return Companies; }
	/** Index of Quit when that many companies are listed. */
	static int32 QuitCompanyChoice(int32 Companies) { return Companies + 1; }
	/** Column headings. The option numbers have none. */
	static constexpr int32 CompanyColumnCount = 4;
	static const TCHAR* CompanyColumnTitle(int32 Index);
	bool IsStartNewCompanyChoice(int32 Index) const;
	bool IsQuitCompanyChoice(int32 Index) const;
	/** The fields for that row. An action row carries its label in Action. */
	FSolidCompanyListRow CompanyChoiceRow(int32 Index) const;
	/** Leave the page. Start new company creates one. An earlier row loads that company. Quit does not. */
	void ConfirmCompanyChoice(int32 Index);

	/** Leave the select-company page and create a world, stronghold, company, and squad. */
	void StartNewCompany();

	/** Ask GET /companies and keep the body for the select-company page. */
	void RequestCompanyList();

	/** The opening script. OpenLevel keeps this instance, and this object with it. */
	FSolidAutoPlaythrough& GetAutoPlaythrough() { return AutoPlaythrough; }
	const FSolidAutoPlaythrough& GetAutoPlaythrough() const { return AutoPlaythrough; }
	bool IsAutoPlaythroughRunning() const { return AutoPlaythrough.IsRunning(); }

	void Capture(const FSolidTravelSession& InSession);
	bool HasSession() const { return bHasSession; }
	const FSolidTravelSession& GetSession() const { return Session; }

	/**
	 * Point Fog values from the open-world terrain map. OpenLevel rebuilds that
	 * map; these values restore the trail after a stronghold or lair visit.
	 */
	void StoreExplorationFog(const TArray<float>& Fog);
	bool HasExplorationFog() const { return bHasExplorationFog; }
	const TArray<float>& GetExplorationFog() const { return ExplorationFog; }

	bool IsInStronghold() const { return bHasSession && Session.bInStronghold; }
	bool WantsStrongholdExit() const { return bHasSession && Session.bExitStronghold; }
	void ClearStrongholdExit();

	bool IsInLair() const { return bHasSession && Session.bInLair; }
	bool WantsLairMouthSpawn() const { return bHasSession && Session.bReturnToLairMouth; }
	void ClearLairMouthSpawn();

	/** A stronghold interior or the Iglin tunnels. */
	bool IsInClosedVisit() const { return IsInStronghold() || IsInLair(); }

	/**
	 * World time for a journal line. A new process advances the date once.
	 * OpenLevel, including the cave, keeps this clock.
	 */
	FSolidWorldTime& GetWorldTime() { return WorldTime; }
	const FSolidWorldTime& GetWorldTime() const { return WorldTime; }

private:
	void BeginWorldSession();
	void RequestExistingWorld(const FString& WorldId, const FString& CompanyId);
	void RequestExistingCompany(const FString& CompanyId);
	void RequestWorldForCompany(const FString& WorldId, const FString& SquadId);
	void PostSquad(const FString& Body);
	void RequestSquadCopy(const FString& SquadId);
	void OpenSquad(const FString& SquadId);
	void ResumeStronghold();
	void ApplyStrongholdRecord(const FString& Body);

	UPROPERTY()
	TObjectPtr<USolidCompany> Company;

	UPROPERTY()
	TObjectPtr<USolidGameState> GameState;

	bool bHasSession = false;
	FSolidTravelSession Session;
	bool bHasExplorationFog = false;
	TArray<float> ExplorationFog;
	/** The play session's clock. A level load keeps this instance, so the clock stays. */
	FSolidWorldTime WorldTime;

	/** The opening script. A level load keeps this instance, so the script stays. */
	FSolidAutoPlaythrough AutoPlaythrough;

	/** Set at startup until a company is chosen. A level load keeps this instance. */
	bool bCompanyChoiceOpen = false;
	/** Set while the copied squad is loading. The start-town move waits. */
	bool bAwaitingSquadPlace = false;
	/** The copied squad's location. The company is placed there. */
	bool bHasSquadPlace = false;
	/** Company captainLocation from the last company read. Empty uses the squad coordinates. */
	FString CaptainLocation;
	FVector SquadPlace = FVector::ZeroVector;
	/** The six companies with the latest modified time. */
	TArray<FSolidCompanyChoice> CompanyChoices;
};
