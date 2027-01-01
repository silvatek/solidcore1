#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidCompany.h"
#include "SolidSquad.generated.h"

class USolidCompany;
class USolidGameState;

/**
 * Squad — Captain plus the companions chosen from the company.
 * Up to 8 assigned battle plans are drawn from the company's available plans, one of which is active.
 * Squad boxes keep an empty gap. The companions with the captain are the filled
 * boxes from the top, and the walk stops at the event cap.
 */
UCLASS()
class SOLIDCORE1_API USolidSquad : public UObject
{
	GENERATED_BODY()

public:
	/** Bind to Company, assign the available plans up to eight keys, and activate F1. The squad boxes start empty. */
	void InitializeFromCompany(USolidCompany* InCompany);

	/**
	 * Put PlanId on the first empty key. A plan already on a key stays where it is.
	 * No empty key leaves the plan available and unassigned.
	 * When no key is active, the first assigned key becomes active.
	 */
	void AssignBattlePlanToFreeKey(int32 PlanId);

	/**
	 * Clear every key that holds PlanId. A hole stays where that key was.
	 * When the active plan is gone, the first assigned key becomes active.
	 */
	void UnassignBattlePlan(int32 PlanId);

	USolidCompany* GetCompany() const { return Company; }

	/** Filled keys. Empty keys between them are holes and are not counted. */
	int32 GetAssignedCount() const;
	const TArray<int32>& GetAssignedBattlePlanIds() const { return AssignedBattlePlanIds; }
	int32 GetActiveAssignedSlot() const { return ActiveAssignedSlot; }

	/**
	 * Eight fixed keys. INDEX_NONE is an empty key and stays where it was put.
	 * Any other missing plan id is skipped. A plan already on a key is skipped.
	 * The list stops at MaxAssignedBattlePlans.
	 */
	bool SetAssignedBattlePlans(const TArray<int32>& PlanIds);

	/** Make a filled assigned key active, 0..7. F1 is slot 0. An empty key returns false. */
	bool SelectAssignedSlot(int32 SlotIndex);

	/** The corner mark goes away. The formation the companions already have stays. */
	void ClearActiveBattlePlan();

	/** Used when no key is active, so the companions keep the formation they had. */
	void SetHeldFormation(ESolidBattleFormation Formation, ESolidBattleSpacing Spacing);

	const FSolidBattlePlan* GetAssignedBattlePlan(int32 SlotIndex) const;
	const FSolidBattlePlan* GetActiveBattlePlan() const;

	ESolidBattleFormation GetActiveFormation() const;
	ESolidBattleSpacing GetActiveSpacing() const;

	FString GetActiveBattlePlanDebugString() const;

	/** Filled squad boxes. An empty box is a hole and is not counted. */
	int32 GetSelectedCompanionCount() const;
	const TArray<int32>& GetSelectedCompanionIndices() const { return SelectedCompanionIndices; }

	/**
	 * Replace the squad boxes (company indexes).
	 * INDEX_NONE is an empty box and stays between filled boxes. A trailing hole is dropped.
	 * Any other missing index, and a companion already in a box, is skipped.
	 * An empty choice is allowed. Returns false when no company is bound.
	 */
	bool SetSelectedCompanions(const TArray<int32>& CompanyCompanionIndices);

	/**
	 * Filled boxes from the top, skipping empty ones.
	 * Only the first MaxCount boxes are walked, so a hole is a gap and the walk stops at the cap.
	 */
	void CollectFieldedCompanions(int32 MaxCount, TArray<FSolidCompanion>& Out) const;

protected:
	UPROPERTY(Transient)
	TObjectPtr<USolidCompany> Company;

	/** Plan ids on the eight keys. INDEX_NONE is an empty key. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad|BattlePlans")
	TArray<int32> AssignedBattlePlanIds;

	/** Index into AssignedBattlePlanIds. INDEX_NONE when no plan is active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad|BattlePlans")
	int32 ActiveAssignedSlot = 0;

	/** Kept when the active plan is cleared, so companions do not change formation. */
	ESolidBattleFormation HeldFormation = ESolidBattleFormation::Line;
	ESolidBattleSpacing HeldSpacing = ESolidBattleSpacing::Standard;

	/** Indices into Company::AllCompanions. INDEX_NONE is an empty box between filled ones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad|Companions")
	TArray<int32> SelectedCompanionIndices;

	void RememberHeldFormation();
};
