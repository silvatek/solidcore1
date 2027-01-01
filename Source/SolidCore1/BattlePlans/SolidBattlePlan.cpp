#include "SolidBattlePlan.h"

bool FSolidBattlePlan::SameAs(const FSolidBattlePlan& Other) const
{
	return Id == Other.Id
		&& Name == Other.Name
		&& Formation == Other.Formation
		&& Spacing == Other.Spacing
		&& AttackOrRetreat == Other.AttackOrRetreat
		&& TargetStrategy == Other.TargetStrategy
		&& Type == Other.Type;
}

bool FSolidBattlePlan::Is(const FString& PlanName) const
{
	return Name == PlanName;
}

bool FSolidBattlePlan::IsParade() const
{
	return Formation == ESolidBattleFormation::Parade;
}

bool FSolidBattlePlan::Attacks() const
{
	return AttackOrRetreat == ESolidAggression::Attack;
}

bool FSolidBattlePlan::Retreats() const
{
	return AttackOrRetreat == ESolidAggression::Retreat;
}

bool FSolidBattlePlan::PicksAtRandom() const
{
	return TargetStrategy == ESolidTargetStrategy::Random;
}

const TArray<FSolidBattlePlan>& SolidBattlePlans::Standard()
{
	static const TArray<FSolidBattlePlan> Plans = []
	{
		TArray<FSolidBattlePlan> Built;
		Built.Add({
			TEXT("Starter"),
			ESolidBattleFormation::Line,
			ESolidBattleSpacing::Standard,
			ESolidAggression::Attack,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::StarterId});
		Built.Add({
			TEXT("Attack"),
			ESolidBattleFormation::Mob,
			ESolidBattleSpacing::Standard,
			ESolidAggression::Attack,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::AttackId});
		Built.Add({
			TEXT("Defend"),
			ESolidBattleFormation::Line,
			ESolidBattleSpacing::Standard,
			ESolidAggression::Retreat,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::DefendId});
		Built.Add({
			TEXT("Parade"),
			ESolidBattleFormation::Parade,
			ESolidBattleSpacing::Standard,
			ESolidAggression::Hold,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::ParadeId});
		Built.Add({
			TEXT("Line"),
			ESolidBattleFormation::Line,
			ESolidBattleSpacing::Standard,
			ESolidAggression::Retreat,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::LineId});
		Built.Add({
			TEXT("Column"),
			ESolidBattleFormation::Column,
			ESolidBattleSpacing::Standard,
			ESolidAggression::Retreat,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::ColumnId});
		Built.Add({
			TEXT("Tight mob"),
			ESolidBattleFormation::Mob,
			ESolidBattleSpacing::Narrow,
			ESolidAggression::Attack,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::TightMobId});
		Built.Add({
			TEXT("Loose mob"),
			ESolidBattleFormation::Mob,
			ESolidBattleSpacing::Wide,
			ESolidAggression::Attack,
			ESolidTargetStrategy::Random,
			ESolidBattlePlanType::Standard,
			SolidBattlePlans::LooseMobId});
		return Built;
	}();
	return Plans;
}
