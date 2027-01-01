#pragma once

#include "CoreMinimal.h"
#include "SolidBattlePlan.generated.h"

/** How Companions arrange relative to the Captain while a Battle Plan is active. */
UENUM(BlueprintType)
enum class ESolidBattleFormation : uint8
{
	/** Companions abreast to the Captain's sides. */
	Line UMETA(DisplayName = "Line"),
	/** Companions in a file behind the Captain. */
	Column UMETA(DisplayName = "Column"),
	/** Companions clustered behind the Captain (triangle for two). */
	Mob UMETA(DisplayName = "Mob"),
	/** Companions abreast in front of the Captain, facing him. */
	Parade UMETA(DisplayName = "Parade"),
};

/** How far Companions keep from the Captain and each other. */
UENUM(BlueprintType)
enum class ESolidBattleSpacing : uint8
{
	Narrow UMETA(DisplayName = "Narrow"),
	Standard UMETA(DisplayName = "Standard"),
	Wide UMETA(DisplayName = "Wide"),
};

/** Attack, hold, or retreat, stored on a battle plan. */
enum class ESolidAggression : uint8
{
	Attack,
	Hold,
	Retreat,
};

/** How a battle plan picks a target. The only value is Random. */
enum class ESolidTargetStrategy : uint8
{
	Random,
};

/** Standard plans are defined in game code. Custom plans will be defined by the player. */
enum class ESolidBattlePlanType : uint8
{
	Standard,
	Custom,
};

/**
 * One battle plan. The company holds the available plans.
 * Id, name, formation, spacing, aggression, target strategy, and type are what the plan is. The squad assigns from those available plans.
 * 
 * - "Standard" battle plans are defined in game code.
 * - "Custom" battle plans will be defined by the player, but aren't implemented yet.
 * - A Company has a list of "available" battle plans; these can be standard or custom, and there is no limit to the number.
 * - A Squad has a list of up to 8 "assigned" battle plans, a strict subset of the company's available plans
 * - One of the assigned battle plans will be the "active" battle plan
 * 
 * Individual Standard battle plans, and the ability to create custom plans, are unlocked by completing storyline events.
 */
class FSolidBattlePlan
{
public:
	FString Name;
	ESolidBattleFormation Formation = ESolidBattleFormation::Column;
	ESolidBattleSpacing Spacing = ESolidBattleSpacing::Standard;
	/** Attack, hold, or retreat. */
	ESolidAggression AttackOrRetreat = ESolidAggression::Attack;
	/** How this plan picks a target. */
	ESolidTargetStrategy TargetStrategy = ESolidTargetStrategy::Random;
	/** Standard, defined in game code, or Custom, defined by the player. */
	ESolidBattlePlanType Type = ESolidBattlePlanType::Standard;
	/** Unique plan id. Standard plans set this in game code. 0 means unset. */
	int32 Id = 0;

	/** True when the id, name, formation, spacing, aggression, target strategy, and type are the same. */
	bool SameAs(const FSolidBattlePlan& Other) const;

	/** True when this plan has that name. */
	bool Is(const FString& PlanName) const;

	/** True when companions stand in front of the captain and face him. */
	bool IsParade() const;

	/** True when this plan stores attack. */
	bool Attacks() const;

	/** True when this plan stores retreat. */
	bool Retreats() const;

	/** True when this plan picks a target at random. */
	bool PicksAtRandom() const;
};

/**
 * Standard battle plans, defined in game code.
 * Starter, Attack, Defend, Parade, Line, Column, Tight mob, and Loose mob, in that order.
 */
namespace SolidBattlePlans
{
	inline constexpr int32 StarterId = 0x6C2E91A4;
	inline constexpr int32 AttackId = 0x1B8F40D3;
	inline constexpr int32 DefendId = 0x273C15E8;
	inline constexpr int32 ParadeId = 0x2F90B64C;
	inline constexpr int32 LineId = 0x541A7E29;
	inline constexpr int32 ColumnId = 0x58E3C0B7;
	inline constexpr int32 TightMobId = 0x1C16F482;
	inline constexpr int32 LooseMobId = 0x3E7A25D1;

	const TArray<FSolidBattlePlan>& Standard();
}

/**
 * Follow-slot offsets for Companions under a formation + spacing.
 * Returns (AlongForward, AlongRight) in cm relative to the Captain.
 * AlongForward is negative behind the Captain and positive in front (Parade).
 */
namespace SolidBattleFormationSlots
{
	inline constexpr int32 MaxAssignedBattlePlans = 8;

	inline const TCHAR* FormationName(ESolidBattleFormation Formation)
	{
		switch (Formation)
		{
		case ESolidBattleFormation::Line: return TEXT("Line");
		case ESolidBattleFormation::Column: return TEXT("Column");
		case ESolidBattleFormation::Mob: return TEXT("Mob");
		case ESolidBattleFormation::Parade: return TEXT("Parade");
		default: return TEXT("?");
		}
	}

	inline const TCHAR* SpacingName(ESolidBattleSpacing Spacing)
	{
		switch (Spacing)
		{
		case ESolidBattleSpacing::Narrow: return TEXT("Narrow");
		case ESolidBattleSpacing::Standard: return TEXT("Standard");
		case ESolidBattleSpacing::Wide: return TEXT("Wide");
		default: return TEXT("?");
		}
	}

	/** True when companions in slot should turn to look at the Captain. */
	inline bool FacesCaptain(ESolidBattleFormation Formation)
	{
		return Formation == ESolidBattleFormation::Parade;
	}

	/**
	 * Face the Captain only after arriving in a formation that looks at him.
	 * While walking to the slot, companions still face their travel direction.
	 */
	inline bool ShouldFaceCaptain(
		ESolidBattleFormation Formation,
		float PlanarDistanceCm,
		float AcceptanceRadiusCm)
	{
		return FacesCaptain(Formation) && PlanarDistanceCm <= FMath::Max(AcceptanceRadiusCm, 0.f);
	}

	/** Yaw in degrees so someone at FromXY looks at ToXY. Unchanged direction returns 0. */
	inline float YawFacingPoint(FVector2D FromXY, FVector2D ToXY)
	{
		const FVector2D Delta = ToXY - FromXY;
		if (Delta.IsNearlyZero())
		{
			return 0.f;
		}
		return FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
	}

	/** How quickly a companion turns to face the Captain (RInterpTo speed). */
	inline constexpr float FaceTurnInterpSpeed = 8.f;

	/** Half of the captain's horizontal view (true sight uses a 90° camera). */
	inline constexpr float CaptainHalfFovDeg = 45.f;

	/** Keep bodies inside this fraction of the view so they are not cropped at the edge. */
	inline constexpr float ParadeViewFill = 0.65f;

	/** Half-width of a companion body, past the slot center (cm). */
	inline constexpr float ParadeBodyHalfWidthCm = 90.f;

	/** Feet sit this far below the captain's eyes (capsule half-height + eye offset, cm). */
	inline constexpr float ParadeFeetBelowEyeCm = 160.f;

	/** Companions may stop this far short of the slot (matches the follow acceptance radius, cm). */
	inline constexpr float ParadeArrivalSlackCm = 90.f;

	/** Do not march the rank out toward the fog curtain (cm). */
	inline constexpr float ParadeMaxFrontCm = 1400.f;

	/** Lateral half-span of a two-companion parade rank before spacing scale (cm). */
	inline constexpr float ParadeSideCm = 160.f;

	inline float CaptainHalfVerticalFovDeg()
	{
		const float HalfH = FMath::DegreesToRadians(CaptainHalfFovDeg);
		return FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(HalfH) / (16.f / 9.f)));
	}

	/**
	 * How far in front of the captain a parade rank must stand so the bodies fit
	 * in his view, including companions who stop short of the slot.
	 * A very wide rank is capped at ParadeMaxFrontCm.
	 */
	inline float ParadeStandingFrontCm(float HalfSpanCm)
	{
		const float LimitH = FMath::DegreesToRadians(CaptainHalfFovDeg * ParadeViewFill);
		const float LimitV = FMath::DegreesToRadians(CaptainHalfVerticalFovDeg() * ParadeViewFill);
		const float Outer = FMath::Max(0.f, HalfSpanCm) + ParadeBodyHalfWidthCm;
		const float HorizontalFit = Outer / FMath::Max(FMath::Tan(LimitH), 0.05f);
		const float VerticalFit = ParadeFeetBelowEyeCm / FMath::Max(FMath::Tan(LimitV), 0.05f);
		return FMath::Min(FMath::Max(HorizontalFit, VerticalFit) + ParadeArrivalSlackCm, ParadeMaxFrontCm);
	}

	/** Multiplier applied to base formation offsets. */
	inline float SpacingScale(ESolidBattleSpacing Spacing)
	{
		switch (Spacing)
		{
		case ESolidBattleSpacing::Narrow: return 0.65f;
		case ESolidBattleSpacing::Wide: return 1.45f;
		case ESolidBattleSpacing::Standard:
		default: return 1.f;
		}
	}

	inline FVector2D SlotOffset(
		ESolidBattleFormation Formation,
		int32 SlotIndex,
		int32 CompanionCount,
		ESolidBattleSpacing Spacing = ESolidBattleSpacing::Standard)
	{
		const int32 Count = FMath::Max(CompanionCount, 1);
		const int32 Index = FMath::Clamp(SlotIndex, 0, Count - 1);
		const float Scale = SpacingScale(Spacing);

		FVector2D Base = FVector2D::ZeroVector;
		switch (Formation)
		{
		case ESolidBattleFormation::Line:
		{
			// Slightly behind, spread across the Captain's flanks.
			constexpr float BackCm = 40.f;
			constexpr float SideCm = 220.f;
			if (Count == 1)
			{
				Base = FVector2D(-BackCm, 0.f);
			}
			else
			{
				const float T = (static_cast<float>(Index) / static_cast<float>(Count - 1)) * 2.f - 1.f;
				Base = FVector2D(-BackCm, T * SideCm);
			}
			break;
		}
		case ESolidBattleFormation::Column:
		{
			constexpr float FirstBackCm = 280.f;
			constexpr float RankSpacingCm = 240.f;
			Base = FVector2D(-(FirstBackCm + RankSpacingCm * Index), 0.f);
			break;
		}
		case ESolidBattleFormation::Parade:
		{
			float HalfSpan = (Count <= 1) ? 0.f : ParadeSideCm * Scale;
			const float LimitH = FMath::DegreesToRadians(CaptainHalfFovDeg * ParadeViewFill);
			const float UsableHalfSpan = FMath::Max(
				0.f,
				(ParadeMaxFrontCm - ParadeArrivalSlackCm) * FMath::Tan(LimitH) - ParadeBodyHalfWidthCm);
			HalfSpan = FMath::Min(HalfSpan, UsableHalfSpan);
			const float Front = ParadeStandingFrontCm(HalfSpan);
			if (Count <= 1)
			{
				return FVector2D(Front, 0.f);
			}
			const float T = (static_cast<float>(Index) / static_cast<float>(Count - 1)) * 2.f - 1.f;
			return FVector2D(Front, T * HalfSpan);
		}
		case ESolidBattleFormation::Mob:
		default:
		{
			// Triangle base behind the Captain for two Companions.
			constexpr float BackCm = 240.f;
			constexpr float SideCm = 140.f;
			if (Count == 1)
			{
				Base = FVector2D(-BackCm, 0.f);
			}
			else
			{
				const float T = (static_cast<float>(Index) / static_cast<float>(Count - 1)) * 2.f - 1.f;
				Base = FVector2D(-BackCm, T * SideCm);
			}
			break;
		}
		}

		return Base * Scale;
	}
}

/** The battle-plan list under the tech readout. */
namespace SolidBattlePlanList
{
	/** Hidden while the squad has fewer than two plans on keys, and hidden in the stronghold. */
	inline bool IsShown(const int32 AssignedCount, const bool bInStronghold = false)
	{
		return !bInStronghold && AssignedCount >= 2;
	}
}

/**
 * Gamepad chords for the eight assigned slots.
 * The face order is bottom, right, left, top: A B X Y, and Cross Circle Square Triangle.
 * Left shoulder is the first four slots. Right shoulder is the last four.
 * A face button with no shoulder is not a plan. Both shoulders use the left.
 */
namespace SolidBattlePlanInput
{
	enum class EFace : uint8
	{
		Bottom,
		Right,
		Left,
		Top,
	};

	inline constexpr int32 FaceCount = 4;

	inline int32 SlotForShoulderAndFace(const bool bLeftShoulder, const bool bRightShoulder, const EFace Face)
	{
		if (!bLeftShoulder && !bRightShoulder)
		{
			return INDEX_NONE;
		}
		const int32 FaceIndex = static_cast<int32>(Face);
		if (FaceIndex < 0 || FaceIndex >= FaceCount)
		{
			return INDEX_NONE;
		}
		return (bLeftShoulder ? 0 : SolidBattleFormationSlots::MaxAssignedBattlePlans / 2) + FaceIndex;
	}
}
