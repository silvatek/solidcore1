#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** Raven sight is the third-person squad camera. True sight is first person. */
enum class ESolidSight : uint8
{
	Raven,
	True,
	Falcon,
	Eagle,
};

class USolidTerrainMap;

/** F9 view toggle. Pure helpers — no actor spawning (safe for automation). */
namespace SolidSight
{
	/** Right stick click. The same toggle as F9. */
	inline FKey ControllerToggleKey()
	{
		return EKeys::Gamepad_RightThumbstick;
	}

	inline bool IsTrueSight(ESolidSight Sight)
	{
		return Sight == ESolidSight::True;
	}

	inline bool IsFalconSight(ESolidSight Sight)
	{
		return Sight == ESolidSight::Falcon;
	}

	inline bool IsEagleSight(ESolidSight Sight)
	{
		return Sight == ESolidSight::Eagle;
	}

	/** Falcon sight and eagle sight stay outside the stronghold. */
	inline bool AllowedInStronghold(const ESolidSight Sight)
	{
		return !IsFalconSight(Sight) && !IsEagleSight(Sight);
	}

	/**
	 * Fog that blocks a camera at this world XY.
	 * The nearest terrain point and each neighbour that exists. 0 only when every
	 * one of those is 0. Missing map is blocked.
	 */
	float CameraGroundFog(const USolidTerrainMap& Map, float WorldX, float WorldY);

	/**
	 * Largest scale in [0, 1] along a boom where FogAtScale is still clear.
	 * FogAtScale(0) is the boom anchor. FogAtScale(1) is the desired camera.
	 * Returns 1 when the desired camera is already clear, or when the anchor is
	 * already over fog (do not collapse the boom).
	 */
	template <typename FogAtScaleFunc>
	float MaxClearScale(FogAtScaleFunc&& FogAtScale)
	{
		if (FogAtScale(1.f) <= 0.f)
		{
			return 1.f;
		}
		if (FogAtScale(0.f) > 0.f)
		{
			return 1.f;
		}

		float Lo = 0.f;
		float Hi = 1.f;
		for (int32 Step = 0; Step < 12; ++Step)
		{
			const float Mid = (Lo + Hi) * 0.5f;
			if (FogAtScale(Mid) > 0.f)
			{
				Hi = Mid;
			}
			else
			{
				Lo = Mid;
			}
		}
		return Lo;
	}

	inline ESolidSight Toggle(ESolidSight Sight)
	{
		return IsTrueSight(Sight) ? ESolidSight::Raven : ESolidSight::True;
	}

	/** Which sights F9 may land on. True sight starts available. */
	struct FAvailable
	{
		bool bTrue = true;
		bool bRaven = false;
		bool bFalcon = false;
		bool bEagle = false;
	};

	inline bool IsAvailable(const ESolidSight Sight, const FAvailable& Available)
	{
		switch (Sight)
		{
		case ESolidSight::True: return Available.bTrue;
		case ESolidSight::Raven: return Available.bRaven;
		case ESolidSight::Falcon: return Available.bFalcon;
		case ESolidSight::Eagle: return Available.bEagle;
		default: return false;
		}
	}

	/** The next mode in F9 order: true, raven, falcon, eagle. */
	inline ESolidSight Next(const ESolidSight Sight)
	{
		switch (Sight)
		{
		case ESolidSight::True: return ESolidSight::Raven;
		case ESolidSight::Raven: return ESolidSight::Falcon;
		case ESolidSight::Falcon: return ESolidSight::Eagle;
		case ESolidSight::Eagle: return ESolidSight::True;
		default: return ESolidSight::True;
		}
	}

	/**
	 * F9. Walks that order and skips a mode that is locked.
	 * Stays on the current mode when no other mode is available.
	 */
	inline ESolidSight Cycle(const ESolidSight Sight, const FAvailable& Available)
	{
		ESolidSight Candidate = Sight;
		for (int32 Step = 0; Step < 4; ++Step)
		{
			Candidate = Next(Candidate);
			if (IsAvailable(Candidate, Available))
			{
				return Candidate;
			}
		}
		return Sight;
	}

	/**
	 * Look used after a sight change. True sight is horizontal: pitch and roll are 0.
	 * Yaw stays, so the captain still faces the same way. Raven sight keeps the tilt.
	 */
	inline FRotator ViewForSight(const ESolidSight Sight, const FRotator& View)
	{
		if (!IsTrueSight(Sight))
		{
			return View;
		}
		return FRotator(0.f, View.Yaw, 0.f);
	}

	inline const TCHAR* Label(ESolidSight Sight)
	{
		switch (Sight)
		{
		case ESolidSight::True: return TEXT("True sight");
		case ESolidSight::Falcon: return TEXT("Falcon sight");
		case ESolidSight::Eagle: return TEXT("Eagle sight");
		case ESolidSight::Raven:
		default: return TEXT("Raven sight");
		}
	}

	/** Top-right bird or eye. Falcon and eagle use the same eagle as raven. */
	inline const TCHAR* Marker(ESolidSight Sight)
	{
		return IsTrueSight(Sight) ? TEXT("\U0001F441") : TEXT("\U0001F985");
	}

	/** Glyph behind the bird. Empty for true sight and raven sight. */
	inline const TCHAR* Mark(ESolidSight Sight)
	{
		switch (Sight)
		{
		case ESolidSight::Falcon: return TEXT("+");
		case ESolidSight::Eagle: return TEXT("\U0001F310");
		default: return TEXT("");
		}
	}

	inline bool HasMark(const ESolidSight Sight)
	{
		const TCHAR* Glyph = Mark(Sight);
		return Glyph != nullptr && Glyph[0] != 0;
	}

	/** Oval width in pixels. The same oval for every sight. */
	inline float ChipWidth(const ESolidSight Sight)
	{
		(void)Sight;
		return 72.f;
	}

	/** The globe is larger than the plus. The bird stays at 28. */
	inline float MarkFontSize(const ESolidSight Sight)
	{
		return Sight == ESolidSight::Eagle ? 28.f : 20.f;
	}

	/**
	 * Top-right oval. Hidden until raven sight unlocks, and while the shown panel hides the HUD.
	 */
	inline bool ShowsIndicator(const bool bRavenSightEnabled, const bool bHudHidden)
	{
		return bRavenSightEnabled && !bHudHidden;
	}
}

#include "SolidTrueSight.h"
#include "SolidFalconSight.h"
#include "SolidEagleSight.h"
