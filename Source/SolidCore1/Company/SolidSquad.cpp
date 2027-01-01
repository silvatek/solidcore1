#include "Company/SolidSquad.h"
#include "Company/SolidCompany.h"
#include "SolidGameState.h"

void USolidSquad::InitializeFromCompany(USolidCompany* InCompany)
{
	Company = InCompany;
	if (!Company)
	{
		AssignedBattlePlanIds.Reset();
		ActiveAssignedSlot = 0;
		HeldFormation = ESolidBattleFormation::Line;
		HeldSpacing = ESolidBattleSpacing::Standard;
		SelectedCompanionIndices.Reset();
		return;
	}

	Company->InitializeDefaultBattlePlans();
	Company->InitializeDefaultCompanions();

	TArray<int32> Starter;
	for (int32 Index = 0; Index < Company->GetBattlePlanCount()
		&& Starter.Num() < SolidBattleFormationSlots::MaxAssignedBattlePlans;
		++Index)
	{
		if (const FSolidBattlePlan* Plan = Company->GetBattlePlan(Index))
		{
			Starter.Add(Plan->Id);
		}
	}
	SetAssignedBattlePlans(Starter);

	// Default active: F1. The play state then keeps the enabled plans.
	ActiveAssignedSlot = 0;
	RememberHeldFormation();

	// Nobody walks out until the player puts them in a box.
	SelectedCompanionIndices.Reset();
}

void USolidSquad::AssignBattlePlanToFreeKey(const int32 PlanId)
{
	if (!Company || PlanId == INDEX_NONE || PlanId == 0 || !Company->GetBattlePlanById(PlanId))
	{
		return;
	}
	if (AssignedBattlePlanIds.Num() < SolidBattleFormationSlots::MaxAssignedBattlePlans)
	{
		AssignedBattlePlanIds.SetNum(SolidBattleFormationSlots::MaxAssignedBattlePlans);
		for (int32 Slot = 0; Slot < AssignedBattlePlanIds.Num(); ++Slot)
		{
			if (AssignedBattlePlanIds[Slot] == 0)
			{
				AssignedBattlePlanIds[Slot] = INDEX_NONE;
			}
		}
	}
	for (const int32 AssignedId : AssignedBattlePlanIds)
	{
		if (AssignedId == PlanId)
		{
			return;
		}
	}
	for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
	{
		if (AssignedBattlePlanIds[Slot] == INDEX_NONE || AssignedBattlePlanIds[Slot] == 0)
		{
			AssignedBattlePlanIds[Slot] = PlanId;
			break;
		}
	}
	if (!GetActiveBattlePlan())
	{
		for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
		{
			if (GetAssignedBattlePlan(Slot))
			{
				SelectAssignedSlot(Slot);
				break;
			}
		}
	}
}

void USolidSquad::UnassignBattlePlan(const int32 PlanId)
{
	if (PlanId == INDEX_NONE || PlanId == 0)
	{
		return;
	}
	for (int32& AssignedId : AssignedBattlePlanIds)
	{
		if (AssignedId == PlanId)
		{
			AssignedId = INDEX_NONE;
		}
	}
	if (GetActiveBattlePlan())
	{
		return;
	}
	for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
	{
		if (GetAssignedBattlePlan(Slot))
		{
			SelectAssignedSlot(Slot);
			return;
		}
	}
	ActiveAssignedSlot = INDEX_NONE;
}

int32 USolidSquad::GetAssignedCount() const
{
	int32 Count = 0;
	for (const int32 PlanId : AssignedBattlePlanIds)
	{
		if (PlanId != INDEX_NONE && PlanId != 0)
		{
			++Count;
		}
	}
	return Count;
}

bool USolidSquad::SetAssignedBattlePlans(const TArray<int32>& PlanIds)
{
	if (!Company)
	{
		AssignedBattlePlanIds.Reset();
		ActiveAssignedSlot = 0;
		return false;
	}

	TArray<int32> Next;
	Next.Init(INDEX_NONE, SolidBattleFormationSlots::MaxAssignedBattlePlans);
	int32 Write = 0;
	for (const int32 PlanId : PlanIds)
	{
		if (Write >= SolidBattleFormationSlots::MaxAssignedBattlePlans)
		{
			break;
		}
		if (PlanId == INDEX_NONE)
		{
			Next[Write++] = INDEX_NONE;
			continue;
		}
		if (!Company->GetBattlePlanById(PlanId))
		{
			continue;
		}
		bool bAlready = false;
		for (int32 Slot = 0; Slot < Write; ++Slot)
		{
			if (Next[Slot] == PlanId)
			{
				bAlready = true;
				break;
			}
		}
		if (bAlready)
		{
			continue;
		}
		Next[Write++] = PlanId;
	}

	AssignedBattlePlanIds = Next;

	int32 Filled = 0;
	int32 LastFilled = INDEX_NONE;
	for (int32 Slot = 0; Slot < Next.Num(); ++Slot)
	{
		if (Next[Slot] != INDEX_NONE)
		{
			++Filled;
			LastFilled = Slot;
		}
	}
	if (Filled == 0)
	{
		ActiveAssignedSlot = 0;
		return false;
	}
	if (ActiveAssignedSlot != INDEX_NONE && !GetAssignedBattlePlan(ActiveAssignedSlot))
	{
		ActiveAssignedSlot = LastFilled;
	}
	RememberHeldFormation();
	return true;
}

bool USolidSquad::SelectAssignedSlot(const int32 SlotIndex)
{
	if (!GetAssignedBattlePlan(SlotIndex))
	{
		return false;
	}
	ActiveAssignedSlot = SlotIndex;
	RememberHeldFormation();
	return true;
}

void USolidSquad::ClearActiveBattlePlan()
{
	ActiveAssignedSlot = INDEX_NONE;
}

void USolidSquad::SetHeldFormation(
	const ESolidBattleFormation Formation,
	const ESolidBattleSpacing Spacing)
{
	HeldFormation = Formation;
	HeldSpacing = Spacing;
}

void USolidSquad::RememberHeldFormation()
{
	if (const FSolidBattlePlan* Plan = GetActiveBattlePlan())
	{
		HeldFormation = Plan->Formation;
		HeldSpacing = Plan->Spacing;
	}
}

const FSolidBattlePlan* USolidSquad::GetAssignedBattlePlan(const int32 SlotIndex) const
{
	if (!Company || !AssignedBattlePlanIds.IsValidIndex(SlotIndex))
	{
		return nullptr;
	}
	return Company->GetBattlePlanById(AssignedBattlePlanIds[SlotIndex]);
}

const FSolidBattlePlan* USolidSquad::GetActiveBattlePlan() const
{
	return GetAssignedBattlePlan(ActiveAssignedSlot);
}

ESolidBattleFormation USolidSquad::GetActiveFormation() const
{
	if (const FSolidBattlePlan* Plan = GetActiveBattlePlan())
	{
		return Plan->Formation;
	}
	return HeldFormation;
}

ESolidBattleSpacing USolidSquad::GetActiveSpacing() const
{
	if (const FSolidBattlePlan* Plan = GetActiveBattlePlan())
	{
		return Plan->Spacing;
	}
	return HeldSpacing;
}

FString USolidSquad::GetActiveBattlePlanDebugString() const
{
	const FSolidBattlePlan* Plan = GetActiveBattlePlan();
	if (!Plan)
	{
		return TEXT("BattlePlan <none>");
	}
	return FString::Printf(
		TEXT("BattlePlan F%d/%d %s (%s, %s)"),
		ActiveAssignedSlot + 1,
		GetAssignedCount(),
		*Plan->Name,
		SolidBattleFormationSlots::FormationName(Plan->Formation),
		SolidBattleFormationSlots::SpacingName(Plan->Spacing));
}

int32 USolidSquad::GetSelectedCompanionCount() const
{
	int32 Count = 0;
	for (const int32 CompanyIndex : SelectedCompanionIndices)
	{
		if (CompanyIndex != INDEX_NONE)
		{
			++Count;
		}
	}
	return Count;
}

bool USolidSquad::SetSelectedCompanions(const TArray<int32>& CompanyCompanionIndices)
{
	SelectedCompanionIndices.Reset();
	if (!Company)
	{
		return false;
	}

	for (const int32 CompanyIndex : CompanyCompanionIndices)
	{
		if (CompanyIndex == INDEX_NONE)
		{
			SelectedCompanionIndices.Add(INDEX_NONE);
			continue;
		}
		if (!Company->GetCompanion(CompanyIndex))
		{
			continue;
		}
		if (SelectedCompanionIndices.Contains(CompanyIndex))
		{
			continue;
		}
		SelectedCompanionIndices.Add(CompanyIndex);
	}

	while (SelectedCompanionIndices.Num() > 0 && SelectedCompanionIndices.Last() == INDEX_NONE)
	{
		SelectedCompanionIndices.Pop();
	}
	return true;
}

void USolidSquad::CollectFieldedCompanions(const int32 MaxCount, TArray<FSolidCompanion>& Out) const
{
	Out.Reset();
	if (!Company || MaxCount <= 0)
	{
		return;
	}

	const int32 Slots = FMath::Min(MaxCount, SelectedCompanionIndices.Num());
	for (int32 Slot = 0; Slot < Slots; ++Slot)
	{
		const FSolidCompanion* Companion = Company->GetCompanion(SelectedCompanionIndices[Slot]);
		if (!Companion)
		{
			continue;
		}
		Out.Add(*Companion);
	}
}
