#include "SolidGameState.h"
#include "SolidGameMode.h"
#include "SolidGameInstance.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "Towns/SolidTowns.h"
#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidCompany.h"
#include "Company/SolidSquad.h"
#include "UObject/UObjectIterator.h"

USolidGameState::USolidGameState()
{
	FurnishingCatalog = SolidStrongholdFurniture::StartingCatalog();
}

namespace
{
	bool RequirementsMet(const USolidGameState& State, const SolidEvents::FEvent& Event)
	{
		const int32 Count = FMath::Min(Event.RequireCount, SolidEvents::MaxRequiresPerEvent);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Required = SolidEvents::FindIndexById(Event.Requires[Index]);
			if (Required == INDEX_NONE || Required >= SolidEvents::MaxEvents || !State.bFired[Required])
			{
				return false;
			}
		}
		return true;
	}

	bool TryFireEvent(
		USolidGameState& State,
		USolidCaptain& Captain,
		const int32 Index,
		const FSolidWorldTime::FStamp& When,
		SolidEvents::FResult& Result,
		const bool bForce = false)
	{
		if (Index < 0 || Index >= SolidEvents::DefinitionCount || Index >= SolidEvents::MaxEvents)
		{
			return false;
		}
		if (State.bFired[Index] || (!bForce && !RequirementsMet(State, SolidEvents::StoryEvents[Index])))
		{
			return false;
		}

		const SolidEvents::FEvent& Event = SolidEvents::StoryEvents[Index];
		State.bFired[Index] = true;
		if (State.FiredOrder.Num() < SolidEvents::MaxEvents)
		{
			State.FiredOrder.Add(Index);
		}
		State.GetJournal()->Remember(When, EJournalType::Event, FString(), Index);
		Result.bFired = true;
		const int32 ChangeCount = FMath::Min(Event.ChangeCount, SolidEvents::MaxChangesPerEvent);
		for (int32 ChangeIndex = 0; ChangeIndex < ChangeCount; ++ChangeIndex)
		{
			SolidEvents::ApplyChange(State, Captain, Event.Changes[ChangeIndex], Result);
		}
		return true;
	}

	/** The squad on the game mode that holds this captain's company. */
	USolidSquad* SquadFor(const USolidCaptain& Captain)
	{
		USolidCompany* Company = Cast<USolidCompany>(Captain.GetOuter());
		if (!Company)
		{
			return nullptr;
		}
		UObject* const Owner = Company->GetOuter();
		for (TObjectIterator<ASolidGameMode> It; It; ++It)
		{
			ASolidGameMode* Mode = *It;
			if (Mode->GetOuter() != Owner && Mode->GetGameInstance() != Owner)
			{
				continue;
			}
			USolidSquad* Squad = Mode->GetSquad();
			if (Squad && Squad->GetCompany() == Company)
			{
				return Squad;
			}
		}
		return nullptr;
	}
}

USolidJournal* USolidGameState::GetJournal()
{
	if (!Journal)
	{
		Journal = NewObject<USolidJournal>(this, TEXT("Journal"));
	}
	return Journal;
}

namespace SolidEvents
{

void ApplyChange(
	USolidGameState& State,
	USolidCaptain& Captain,
	const FChange& Change,
	FResult& Result)
{
	switch (Change.Kind)
	{
	case EChange::EnableSight:
		switch (Change.Sight)
		{
		case ESolidSight::Raven:
			Captain.bRavenSightEnabled = true;
			break;
		case ESolidSight::Falcon:
			Captain.bFalconSightEnabled = true;
			break;
		case ESolidSight::Eagle:
			Captain.bEagleSightEnabled = true;
			break;
		case ESolidSight::True:
			Captain.bTrueSightEnabled = true;
			break;
		default:
			break;
		}
		Result.bSetSight = true;
		Result.Sight = Change.Sight;
		break;
	case EChange::MaxSquadSize:
		State.MaxSquadSize = FMath::Max(0, Change.SquadSize);
		Result.MaxSquadSize = State.MaxSquadSize;
		break;
	case EChange::CaptainTitle:
	{
		const ESolidCaptainTitle Previous = Captain.Title;
		Captain.Title = Change.Title;
		Result.bSetTitle = true;
		Result.CaptainTitle = Change.Title;
		if (Previous != Captain.Title && !State.CompanyId.IsEmpty())
		{
			if (USolidGameInstance* Game = Cast<USolidGameInstance>(State.GetOuter()))
			{
				Game->PatchCompany(FString::Printf(
					TEXT("{\"playerTitle\":\"%s\"}"),
					CaptainTitleName(Captain.Title)));
			}
		}
		break;
	}
	case EChange::RepairBridge:
		State.bIglinBridgeRepaired = true;
		Result.bRepairBridge = true;
		break;
	case EChange::EnableCave:
		State.bStrongholdsEnabled = true;
		Result.bEnterStronghold = true;
		break;
	case EChange::ShowMessage:
		Result.bShowMessage = true;
		Result.MessageId = Change.MessageId;
		break;
	case EChange::ClearInventory:
		SolidInventory::Clear(State.Inventory);
		break;
	case EChange::ClearAllFog:
		Result.bClearAllFog = true;
		if (UWorld* World = State.GetWorld())
		{
			if (ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World))
			{
				Streamer->ClearAllExplorationFog();
			}
		}
		break;
	case EChange::EnableStrongholdSize:
	{
		State.bStrongholdsEnabled = true;
		const int32 Index = static_cast<int32>(Change.StrongholdSize);
		if (Index > static_cast<int32>(State.MaxStrongholdSize) && Index < SolidStronghold::SizeCount)
		{
			State.MaxStrongholdSize = Change.StrongholdSize;
		}
		break;
	}
	case EChange::EnableLair:
		if (Change.LairId && Change.LairId[0] && !IsLairEnabled(State, Change.LairId))
		{
			if (State.EnabledLairs.Num() < MaxEnabledLairs)
			{
				State.EnabledLairs.Add(Change.LairId);
			}
		}
		break;
	case EChange::EnableBattlePlan:
	case EChange::DisableBattlePlan:
	{
		USolidCompany* Company = Cast<USolidCompany>(Captain.GetOuter());
		if (!Company || !Change.BattlePlanName || !Change.BattlePlanName[0])
		{
			break;
		}
		SeedBattlePlans(State, *Company);
		const int32 PlanIndex = Company->FindBattlePlanIndexByName(Change.BattlePlanName);
		const FSolidBattlePlan* Known = PlanIndex != INDEX_NONE ? Company->GetBattlePlan(PlanIndex) : nullptr;
		const int32 KnownId = Known ? Known->Id : 0;
		USolidSquad* Squad = SquadFor(Captain);
		if (Change.Kind == EChange::EnableBattlePlan)
		{
			const bool bWasAvailable = PlanIndex != INDEX_NONE;
			if (!Company->EnableBattlePlan(Change.BattlePlanName)
				&& Company->FindBattlePlanIndexByName(Change.BattlePlanName) == INDEX_NONE)
			{
				break;
			}
			if (!bWasAvailable && Squad)
			{
				const int32 EnabledIndex = Company->FindBattlePlanIndexByName(Change.BattlePlanName);
				if (const FSolidBattlePlan* Enabled = Company->GetBattlePlan(EnabledIndex))
				{
					Squad->AssignBattlePlanToFreeKey(Enabled->Id);
				}
			}
		}
		else
		{
			Company->DisableBattlePlan(Change.BattlePlanName);
			if (Squad && KnownId != 0)
			{
				Squad->UnassignBattlePlan(KnownId);
			}
		}
		break;
	}
	case EChange::AddCompanion:
	{
		if (!Change.CompanionName || !Change.CompanionName[0])
		{
			break;
		}
		USolidCompany* Company = Cast<USolidCompany>(Captain.GetOuter());
		if (!Company)
		{
			break;
		}
		const TArray<FSolidCompanion>& Catalog = SolidCompanions::AllCompanions();
		int32 CatalogIndex = INDEX_NONE;
		for (int32 CandidateIndex = 0; CandidateIndex < Catalog.Num(); ++CandidateIndex)
		{
			if (Catalog[CandidateIndex].Name.Equals(Change.CompanionName, ESearchCase::IgnoreCase))
			{
				CatalogIndex = CandidateIndex;
				break;
			}
		}
		if (CatalogIndex == INDEX_NONE
			|| Company->FindCompanionIndexByName(Catalog[CatalogIndex].Name) != INDEX_NONE)
		{
			break;
		}
		Company->InitializeDefaultCharacterMeshes();
		FSolidCompanion Copy = Catalog[CatalogIndex];
		Copy.CharacterMeshIndex = Company->FindCharacterMeshIndexByName(TEXT("Viking"));
		const int32 Index = Company->AddCompanion(Copy);
		if (!State.CompanyId.IsEmpty())
		{
			if (USolidGameInstance* Game = Cast<USolidGameInstance>(State.GetOuter()))
			{
				Game->AddCompanyCompanion(Catalog[CatalogIndex].Name);
			}
		}
		USolidSquad* Squad = SquadFor(Captain);
		// A free box takes the copy when this companion's place in the global list is inside the cap.
		// Dragongate adds Max, Morgan, and Quinn while the cap is still below their place, so an open box stays empty.
		if (!Squad
			|| CatalogIndex >= State.MaxSquadSize
			|| Squad->GetSelectedCompanionCount() >= State.MaxSquadSize)
		{
			break;
		}
		if (Squad->GetSelectedCompanionIndices().Contains(Index))
		{
			break;
		}
		TArray<int32> Next = Squad->GetSelectedCompanionIndices();
		Next.Add(Index);
		Squad->SetSelectedCompanions(Next);
		break;
	}
	default:
		break;
	}
}

void SeedBattlePlans(USolidGameState& State, USolidCompany& Company)
{
	if (State.bBattlePlansSeeded)
	{
		return;
	}
	Company.InitializeDefaultBattlePlans();
	if (Company.GetBattlePlanCount() <= 0)
	{
		return;
	}
	State.bBattlePlansSeeded = true;
}

bool IsBattlePlanEnabled(const USolidCompany& Company, const TCHAR* Name)
{
	return Name && Name[0] && Company.FindBattlePlanIndexByName(Name) != INDEX_NONE;
}

namespace
{
	int32 SlotForPlanName(const USolidSquad& Squad, const FString& Name)
	{
		if (Name.IsEmpty())
		{
			return INDEX_NONE;
		}
		for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
		{
			const FSolidBattlePlan* Plan = Squad.GetAssignedBattlePlan(Slot);
			if (Plan && Plan->Is(Name))
			{
				return Slot;
			}
		}
		return INDEX_NONE;
	}
}

void RestoreAssignedBattlePlans(
	USolidSquad& Squad,
	USolidGameState& State,
	const TArray<int32>& AssignedIndices,
	const int32 ActiveSlot,
	const bool bActive,
	const uint8 HeldFormation,
	const uint8 HeldSpacing)
{
	USolidCompany* Company = Squad.GetCompany();
	if (!Company)
	{
		return;
	}
	SeedBattlePlans(State, *Company);

	FString ActiveName;
	if (bActive && AssignedIndices.IsValidIndex(ActiveSlot))
	{
		if (const FSolidBattlePlan* Plan = Company->GetBattlePlanById(AssignedIndices[ActiveSlot]))
		{
			ActiveName = Plan->Name;
		}
	}

	if (AssignedIndices.Num() > 0)
	{
		Squad.SetAssignedBattlePlans(AssignedIndices);
	}

	if (!bActive)
	{
		Squad.SetHeldFormation(
			static_cast<ESolidBattleFormation>(HeldFormation),
			static_cast<ESolidBattleSpacing>(HeldSpacing));
		Squad.ClearActiveBattlePlan();
		return;
	}

	const int32 ByName = SlotForPlanName(Squad, ActiveName);
	if (ByName != INDEX_NONE)
	{
		Squad.SelectAssignedSlot(ByName);
		return;
	}
	if (Squad.GetAssignedBattlePlan(ActiveSlot))
	{
		Squad.SelectAssignedSlot(ActiveSlot);
	}
}

int32 SquadCount(const USolidGameState& State)
{
	return FMath::Clamp(State.MaxSquadSize, 0, RosterCount);
}

bool IsSightEnabled(const USolidCaptain& Captain, const ESolidSight Sight)
{
	switch (Sight)
	{
	case ESolidSight::True:
		return Captain.bTrueSightEnabled;
	case ESolidSight::Raven:
		return Captain.bRavenSightEnabled;
	case ESolidSight::Falcon:
		return Captain.bFalconSightEnabled;
	case ESolidSight::Eagle:
		return Captain.bEagleSightEnabled;
	default:
		return false;
	}
}

FResult NotifyOccupiedTown(
	USolidGameState& State,
	USolidCaptain& Captain,
	const int32 TownId,
	const FSolidWorldTime::FStamp& When)
{
	FResult Result;
	Result.MaxSquadSize = State.MaxSquadSize;
	Result.CaptainTitle = Captain.Title;
	const int32 PreviousTown = Captain.OccupiedTown;
	if (PreviousTown == TownId)
	{
		return Result;
	}

	Captain.OccupiedTown = TownId;
	// The new-game arrival is none into Iglin. That place is not a move.
	if (PreviousTown == INDEX_NONE && TownId == SolidTowns::Iglin && !State.bAutoPlayDim)
	{
		State.bAutoPlayPlaced = true;
		State.bAutoPlayAnchorValid = false;
	}
	// Leaving Iglin is a move, including a portal.
	if (PreviousTown == SolidTowns::Iglin && TownId != SolidTowns::Iglin)
	{
		State.bAutoPlayDim = true;
	}
	if (TownId == INDEX_NONE)
	{
		return Result;
	}

	for (int32 Index = 0; Index < DefinitionCount; ++Index)
	{
		if (State.bFired[Index])
		{
			continue;
		}

		const FEvent& Event = StoryEvents[Index];
		if (Event.Trigger != ETrigger::EnterTown || Event.Parameter != TownId)
		{
			continue;
		}
		TryFireEvent(State, Captain, Index, When, Result);
	}

	Result.MaxSquadSize = State.MaxSquadSize;
	return Result;
}

FResult NotifyMessageClosed(
	USolidGameState& State,
	USolidCaptain& Captain,
	const TCHAR* MessageId,
	const FSolidWorldTime::FStamp& When)
{
	FResult Result;
	Result.MaxSquadSize = State.MaxSquadSize;
	Result.CaptainTitle = Captain.Title;
	if (!MessageId || !MessageId[0])
	{
		return Result;
	}

	for (int32 Index = 0; Index < DefinitionCount; ++Index)
	{
		const FEvent& Event = StoryEvents[Index];
		if (Event.Trigger != ETrigger::MessageClosed || !Event.MessageId)
		{
			continue;
		}
		if (FCString::Strcmp(Event.MessageId, MessageId) != 0)
		{
			continue;
		}
		TryFireEvent(State, Captain, Index, When, Result);
	}

	Result.MaxSquadSize = State.MaxSquadSize;
	return Result;
}

FResult NotifyCaptainKilled(
	USolidGameState& State,
	USolidCaptain& Captain,
	const FSolidWorldTime::FStamp& When)
{
	FResult Result;
	Result.MaxSquadSize = State.MaxSquadSize;
	Result.CaptainTitle = Captain.Title;

	for (int32 Index = 0; Index < DefinitionCount; ++Index)
	{
		if (StoryEvents[Index].Trigger != ETrigger::CaptainDeath)
		{
			continue;
		}
		TryFireEvent(State, Captain, Index, When, Result);
	}

	Result.MaxSquadSize = State.MaxSquadSize;
	return Result;
}

FResult NotifyGameStart(
	USolidGameState& State,
	USolidCaptain& Captain,
	const FSolidWorldTime::FStamp& When)
{
	FResult Result;
	Result.MaxSquadSize = State.MaxSquadSize;
	Result.CaptainTitle = Captain.Title;

	for (int32 Index = 0; Index < DefinitionCount; ++Index)
	{
		if (StoryEvents[Index].Trigger != ETrigger::GameStart)
		{
			continue;
		}
		TryFireEvent(State, Captain, Index, When, Result);
	}

	Result.MaxSquadSize = State.MaxSquadSize;
	return Result;
}

FResult MarkComplete(
	USolidGameState& State,
	USolidCaptain& Captain,
	const TCHAR* EventId,
	const FSolidWorldTime::FStamp& When)
{
	FResult Result;
	Result.MaxSquadSize = State.MaxSquadSize;
	Result.CaptainTitle = Captain.Title;
	if (!EventId || !EventId[0])
	{
		return Result;
	}

	TryFireEvent(State, Captain, FindIndexById(EventId), When, Result, /*bForce=*/true);
	Result.MaxSquadSize = State.MaxSquadSize;
	return Result;
}

}
