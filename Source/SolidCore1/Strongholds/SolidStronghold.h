#pragma once

#include "CoreMinimal.h"
#include "Strongholds/Furnishings/SolidStrongholdGrid.h"
#include "SolidTerrainTypes.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "UI/SolidUiPanel.h"
#include "SolidStronghold.generated.h"

/** What the company base is. Dungeon is the first; Fortress and Tower come later. */
UENUM()
enum class ESolidStrongholdType : uint8
{
	Dungeon,
	Fortress,
	Tower,
};

/**
 * How grand the company base is.
 * Meagre is the start. Later upgrades move up this list.
 */
UENUM()
enum class ESolidStrongholdSize : uint8
{
	Meagre,
	Humble,
	Average,
	Impressive,
	Grand,
	Stately,
	Imperious,
};

/**
 * One room size. Large, medium, and small.
 * Dungeon, Fortress, and Tower use these same rooms.
 */
enum class ESolidStrongholdRoom : uint8
{
	Large,
	Medium,
	Small,
};

/** One row on the site stone. Size and type are separate rows. Confirm commits. Cancel leaves. */
enum class ESolidStrongholdChoiceKind : uint8
{
	Size,
	Type,
	Confirm,
	Cancel,
};

/** One row on the site stone. A size row can be shown and disabled. */
struct FSolidStrongholdChoice
{
	ESolidStrongholdChoiceKind Kind = ESolidStrongholdChoiceKind::Size;
	ESolidStrongholdSize Size = ESolidStrongholdSize::Meagre;
	ESolidStrongholdType Type = ESolidStrongholdType::Dungeon;
	bool bEnabled = true;
};

/** The closed visit. Cave is the dungeon trip. Tower is the tower trip. None does not travel. */
enum class ESolidStrongholdTrip : uint8
{
	None,
	Cave,
	Tower,
};

/** Which way a stronghold exit faces. */
enum class ESolidStrongholdOrientation : uint8
{
	NorthFace,
	EastFace,
	SouthFace,
	WestFace,
};

class AActor;
class ASolidStrongholdExterior;
class USolidGameState;
class ASolidTerrainStreamer;
class USolidCompany;
class USolidWorldChart;
class UWorld;
struct FActorSpawnParameters;

/**
 * Where this type's name sign stands, in the exterior actor's centimetres.
 * The pole is a step past the frame edge, along Outward, so the board clears the opening.
 * YawDeg is added to the exterior yaw. 0 faces the actor's local +X.
 */
struct FSolidNameSignPlace
{
	FVector FrameEdgeCm = FVector::ZeroVector;
	FVector2D Outward = FVector2D(0.f, 1.f);
	float YawDeg = 0.f;
};

/**
 * A company base: one type, one size, a name, the map cell it stands on, and the way its exit faces.
 * Dungeon, Fortress, and Tower are the subclasses.
 * These are plain C++ classes, not Unreal objects and not Blueprints.
 */
class FSolidStronghold
{
public:
	FSolidStronghold() = default;
	FSolidStronghold(
		ESolidStrongholdType InType,
		ESolidStrongholdSize InSize,
		FIntPoint InCell = FIntPoint::ZeroValue,
		FVector2D InLocation = FVector2D::ZeroVector);

	virtual ~FSolidStronghold() = default;
	FSolidStronghold(const FSolidStronghold&) = default;
	FSolidStronghold& operator=(const FSolidStronghold&) = default;

	ESolidStrongholdType Type = ESolidStrongholdType::Dungeon;
	ESolidStrongholdSize Size = ESolidStrongholdSize::Meagre;
	/**
	 * What the company calls this stronghold.
	 * A new one is "{size} {type}", such as "Average Tower".
	 * The starting cave is "The Cave" until the player renames it.
	 */
	FString Name;
	/** Map cell. X is the column and Y is the row, counting from 0. Prefer Location. */
	FIntPoint Cell = FIntPoint::ZeroValue;
	/** World centimetres of the cell center. Height is the ground under this point. */
	FVector2D Location = FVector2D::ZeroVector;
	/** Direction the exit faces. The starting cave faces north. */
	ESolidStrongholdOrientation Orientation = ESolidStrongholdOrientation::NorthFace;
	/**
	 * Pieces placed on this stronghold.
	 * The cave starts with the fireplace, the bed, and the chest.
	 * A move carries the list onto the new stronghold and leaves this one empty.
	 */
	TArray<SolidStrongholdFurniture::FPlacedFurnishing> Furnishings;

	/** Wall thickness. The tower and the fortress use this. */
	static constexpr float WallCm = 50.f;
	/** Walking surface to the walking surface above. */
	static constexpr float StoreyCm = 300.f;
	/** Clear width of a door, a gate, and the cave doorway. */
	static constexpr float OpeningCm = 140.f;

	/**
	 * The storage piece at Index, in furnishings order.
	 * Zero is the first chest. A fireplace and a bed are skipped. Null when Index is past those pieces.
	 */
	SolidStrongholdFurniture::FPlacedFurnishing* StorageAt(int32 Index);
	const SolidStrongholdFurniture::FPlacedFurnishing* StorageAt(int32 Index) const;

	/** How many storage pieces this stronghold has. A fireplace and a bed do not count. */
	int32 StorageCount() const;

	/**
	 * Where Piece sits in the storage cycle, or INDEX_NONE when it holds nothing.
	 * The match is the catalogue row and the cell. Zero is the first chest.
	 */
	int32 StorageIndex(const SolidStrongholdFurniture::FPlacedFurnishing& Piece) const;

	/** True when the current code can build this type at Size. */
	virtual bool Supported(ESolidStrongholdSize) const { return false; }

	/** Which trip this type takes. */
	virtual ESolidStrongholdTrip Trip() const { return ESolidStrongholdTrip::None; }

	/**
	 * True when a click on the opening at this map cell may enter.
	 * Active is the company's stronghold. Callers ask the company for that pointer.
	 */
	virtual bool AcceptsEnter(const USolidGameState&, const FSolidStronghold* Active, FIntPoint) const
	{
		return false;
	}

	/** Actor class for this stronghold's exterior. Null when this kind draws none. */
	virtual UClass* ExteriorClass() const { return nullptr; }

	/** Fill an actor of ExteriorClass() from this stronghold. */
	virtual void ConfigureExterior(AActor* Exterior) const {}

	/** Actor class for this stronghold's interior. Null when this kind has no visit. */
	virtual UClass* InteriorClass() const { return nullptr; }

	/**
	 * Fill an actor of InteriorClass() from this stronghold.
	 * The interior places this stronghold's Furnishings.
	 */
	virtual void ConfigureInterior(AActor*) const
	{
	}

	/**
	 * World yaw of that exterior.
	 * A dungeon points local +X along its exit. A tower turns its door toward the grass.
	 */
	virtual float ExteriorYawDeg(
		const USolidWorldChart* Map,
		FVector2D WorldMinXY = FVector2D(-1.f, -1.f),
		FVector2D WorldMaxXY = FVector2D(1.f, 1.f)) const;

	/**
	 * Ground-floor hexes this type keeps at Size.
	 * Empty when that size has no floor. A move onto an empty floor is refused.
	 */
	virtual void CollectGroundHexes(
		ESolidStrongholdSize,
		TArray<SolidStrongholdGrid::FHex>& OutHexes) const
	{
		OutHexes.Reset();
	}

	/** A copy that keeps this subclass, the way a body part clones its own mesh. */
	virtual TUniquePtr<FSolidStronghold> Clone() const;

	/** Centimetres from the cell center to where the captain stands on leaving, along the exit. */
	virtual float ExitReachCm() const { return 250.f; }

	/** Centimetres across the exit that put that stand on the entrance. */
	virtual float ExitLateralCm() const { return 0.f; }

	/** World position just outside the entrance, along Orientation. */
	FVector2D ExitStandXY() const;

	/** Records the direction the exit faces when this type takes it from the map. */
	virtual void RememberExit(
		const USolidWorldChart* Map,
		FVector2D WorldMinXY = FVector2D(-1.f, -1.f),
		FVector2D WorldMaxXY = FVector2D(1.f, 1.f));

	/** After Make sets the size. A tower copies that size's measurements into its plan. */
	virtual void BindPlan() {}

	/**
	 * The frame edge the name sign stands beside.
	 * A dungeon uses the mouth. A tower uses the door. A fortress uses the gate.
	 * The size moves that edge when the measurements do.
	 */
	virtual FSolidNameSignPlace NameSign() const;
};

namespace SolidStronghold
{
	/** An owned dungeon, fortress, or tower of this size, standing at WorldXY. */
	TUniquePtr<FSolidStronghold> Make(
		ESolidStrongholdType Type,
		ESolidStrongholdSize Size,
		FIntPoint Cell,
		FVector2D WorldXY);

	/** The subclass for this enum. The same instance on every call. */
	const FSolidStronghold& TypeOf(ESolidStrongholdType Type);

	/**
	 * Writes Location from the chart for this stronghold's terrain point.
	 * The terrain map supplies the world rectangle.
	 */
	bool Place(
		FSolidStronghold& Stronghold,
		const USolidWorldChart& Chart,
		FVector2D WorldMinXY,
		FVector2D WorldMaxXY);

	/**
	 * Spawns the exterior of each company stronghold.
	 * The stronghold names the actor, the world position, and the facing.
	 */
	void SpawnStrongholds(
		UWorld* World,
		ASolidTerrainStreamer* Streamer,
		const TArray<FSolidStronghold*>& Company,
		const FActorSpawnParameters& SpawnParams,
		TArray<TObjectPtr<ASolidStrongholdExterior>>& Exteriors);
}

/**
 * Camera when the captain arrives.
 * Pitch 0 is level. Yaw is degrees.
 * Inside, yaw 0 looks in (interior +X, away from the mouth) and 180 looks out at the mouth.
 * Outside, yaw is added to the mouth's facing yaw: 0 looks out over the grass, 180 looks back in at the cliff.
 */
struct FSolidStrongholdView
{
	float PitchDeg = 0.f;
	float YawDeg = 0.f;
};

namespace SolidStronghold
{
	inline const ESolidStrongholdType Types[] = {
		ESolidStrongholdType::Dungeon,
		ESolidStrongholdType::Fortress,
		ESolidStrongholdType::Tower,
	};

	inline constexpr ESolidStrongholdSize Sizes[] = {
		ESolidStrongholdSize::Meagre,
		ESolidStrongholdSize::Humble,
		ESolidStrongholdSize::Average,
		ESolidStrongholdSize::Impressive,
		ESolidStrongholdSize::Grand,
		ESolidStrongholdSize::Stately,
		ESolidStrongholdSize::Imperious,
	};

	inline constexpr int32 TypeCount = UE_ARRAY_COUNT(Types);
	inline constexpr int32 SizeCount = UE_ARRAY_COUNT(Sizes);

	/** Usable hexes in one room of this size. A large room is 20, a medium room 12, a small room 6. */
	inline constexpr int32 RoomHexes(const ESolidStrongholdRoom Room)
	{
		switch (Room)
		{
		case ESolidStrongholdRoom::Large: return 20;
		case ESolidStrongholdRoom::Medium: return 12;
		case ESolidStrongholdRoom::Small: return 6;
		default: return 0;
		}
	}

	/**
	 * How many large, medium, and small rooms one stronghold size has.
	 * Dungeon, Fortress, and Tower at that size have these same rooms.
	 * The Meagre cave still uses its fourteen-cell floor. These counts do not replace that floor.
	 */
	struct FRooms
	{
		ESolidStrongholdSize Size = ESolidStrongholdSize::Meagre;
		int32 Large = 0;
		int32 Medium = 0;
		int32 Small = 0;
	};

	/** Rooms for each stronghold size, in the same order as Sizes. */
	inline constexpr FRooms RoomsBySize[] = {
		{ ESolidStrongholdSize::Meagre, 0, 1, 0 },
		{ ESolidStrongholdSize::Humble, 0, 1, 1 },
		{ ESolidStrongholdSize::Average, 0, 1, 2 },
		{ ESolidStrongholdSize::Impressive, 0, 3, 2 },
		{ ESolidStrongholdSize::Grand, 1, 4, 2 },
		{ ESolidStrongholdSize::Stately, 2, 4, 2 },
		{ ESolidStrongholdSize::Imperious, 3, 4, 3 },
	};

	static_assert(UE_ARRAY_COUNT(RoomsBySize) == SizeCount, "every stronghold size has rooms");

	/** Usable hexes in these rooms. */
	inline constexpr int32 Hexes(const FRooms& Rooms)
	{
		return Rooms.Large * RoomHexes(ESolidStrongholdRoom::Large)
			+ Rooms.Medium * RoomHexes(ESolidStrongholdRoom::Medium)
			+ Rooms.Small * RoomHexes(ESolidStrongholdRoom::Small);
	}

	/** The rooms for this stronghold size. A size with no row has none of them. */
	inline FRooms RoomsFor(const ESolidStrongholdSize Size)
	{
		for (const FRooms& Rooms : RoomsBySize)
		{
			if (Rooms.Size == Size)
			{
				return Rooms;
			}
		}
		FRooms None;
		None.Size = Size;
		return None;
	}

	/** The new-game Meagre Dungeon. Later strongholds use "{size} {type}" until renamed. */
	inline const TCHAR* StartingStrongholdName = TEXT("The Cave");

	/** Enter and leave aims for one stronghold. Missing rows use a level in/out aim. */
	struct FVisitView
	{
		ESolidStrongholdType Type = ESolidStrongholdType::Dungeon;
		ESolidStrongholdSize Size = ESolidStrongholdSize::Meagre;
		FSolidStrongholdView Enter;
		FSolidStrongholdView Leave;
	};

	/** Meagre Dungeon: level, into the cave on entry, and level, out over the grass on leave. */
	inline const FVisitView VisitViews[] = {
		{ ESolidStrongholdType::Dungeon, ESolidStrongholdSize::Meagre, { 0.f, 0.f }, { 0.f, 0.f } },
	};

	inline FVisitView VisitViewFor(const FSolidStronghold& Stronghold)
	{
		for (const FVisitView& View : VisitViews)
		{
			if (View.Type == Stronghold.Type && View.Size == Stronghold.Size)
			{
				return View;
			}
		}
		return { Stronghold.Type, Stronghold.Size, { 0.f, 0.f }, { 0.f, 0.f } };
	}

	/** World yaw for the grass outside a mouth that already faces the grass. */
	inline float LeaveYawDeg(const float MouthYawDeg, const FSolidStrongholdView& Leave)
	{
		return FRotator::NormalizeAxis(MouthYawDeg + Leave.YawDeg);
	}

	/** World yaw of an exit. Local +X of the exterior points this way. North is world +Y. */
	inline float OrientationYawDeg(const ESolidStrongholdOrientation Orientation)
	{
		switch (Orientation)
		{
		case ESolidStrongholdOrientation::NorthFace: return 90.f;
		case ESolidStrongholdOrientation::EastFace: return 180.f;
		case ESolidStrongholdOrientation::SouthFace: return -90.f;
		case ESolidStrongholdOrientation::WestFace: return 0.f;
		default: return 90.f;
		}
	}

	/** The cardinal an exit yaw names. 90 is north, 0 is west, -90 is south, 180 is east. */
	inline ESolidStrongholdOrientation OrientationFromYaw(const float YawDeg)
	{
		const float Yaw = FRotator::NormalizeAxis(YawDeg);
		if (FMath::IsNearlyEqual(Yaw, 90.f, 1.f))
		{
			return ESolidStrongholdOrientation::NorthFace;
		}
		if (FMath::IsNearlyEqual(Yaw, 0.f, 1.f))
		{
			return ESolidStrongholdOrientation::WestFace;
		}
		if (FMath::IsNearlyEqual(Yaw, -90.f, 1.f))
		{
			return ESolidStrongholdOrientation::SouthFace;
		}
		return ESolidStrongholdOrientation::EastFace;
	}

	/** Where ExitStronghold stands the captain: just outside the entrance, facing away. */
	struct FExitStand
	{
		FVector2D XY = FVector2D::ZeroVector;
		float YawDeg = 0.f;
		float PitchDeg = 0.f;
	};

	inline FExitStand ExitStand(const FSolidStronghold& Stronghold)
	{
		FExitStand Stand;
		const FVisitView Visit = VisitViewFor(Stronghold);
		Stand.YawDeg = LeaveYawDeg(OrientationYawDeg(Stronghold.Orientation), Visit.Leave);
		Stand.PitchDeg = Visit.Leave.PitchDeg;
		Stand.XY = Stronghold.ExitStandXY();
		return Stand;
	}

	inline const TCHAR* TypeName(ESolidStrongholdType Type)
	{
		switch (Type)
		{
		case ESolidStrongholdType::Dungeon: return TEXT("Dungeon");
		case ESolidStrongholdType::Fortress: return TEXT("Fortress");
		case ESolidStrongholdType::Tower: return TEXT("Tower");
		default: return TEXT("");
		}
	}

	inline const TCHAR* SizeName(ESolidStrongholdSize Size)
	{
		switch (Size)
		{
		case ESolidStrongholdSize::Meagre: return TEXT("Meagre");
		case ESolidStrongholdSize::Humble: return TEXT("Humble");
		case ESolidStrongholdSize::Average: return TEXT("Average");
		case ESolidStrongholdSize::Impressive: return TEXT("Impressive");
		case ESolidStrongholdSize::Grand: return TEXT("Grand");
		case ESolidStrongholdSize::Stately: return TEXT("Stately");
		case ESolidStrongholdSize::Imperious: return TEXT("Imperious");
		default: return TEXT("");
		}
	}

	/** "Meagre Dungeon". */
	inline FString Label(const ESolidStrongholdSize Size, const ESolidStrongholdType Type)
	{
		return FString::Printf(TEXT("%s %s"), SizeName(Size), TypeName(Type));
	}

	inline FString Label(const FSolidStronghold& Stronghold)
	{
		return Label(Stronghold.Size, Stronghold.Type);
	}

	/**
	 * The name before the player chooses one.
	 * "The Cave" for the Meagre Dungeon on the chart marker. Every other stronghold uses Label.
	 */
	FString DefaultName(const FSolidStronghold& Stronghold);

	/** Second line of the entrance hover. */
	inline const TCHAR* EnterHoverPrompt = TEXT("Click to enter");

	/** Stronghold name, then "Click to enter" on the next line. */
	inline FString EnterHover(const FString& Name)
	{
		return Name + TEXT("\n") + EnterHoverPrompt;
	}

	/** Pointer box inside a stronghold. */
	inline const TCHAR* LeaveHover = TEXT("Leave stronghold");

	/** Journal line and click log for going in. The same words for every size and type. */
	inline const TCHAR* EnterLabel = TEXT("Enter stronghold");

	/** Journal line and click log for going out. The same words for every size and type. */
	inline const TCHAR* ExitLabel = TEXT("Exit stronghold");

	/**
	 * The shelf a defined stronghold sits on. The map cell uses this biome.
	 * A size and type with no row keeps the marker's own biome.
	 */
	struct FShelf
	{
		ESolidStrongholdType Type = ESolidStrongholdType::Dungeon;
		ESolidStrongholdSize Size = ESolidStrongholdSize::Meagre;
		ESolidBiome Biome = ESolidBiome::Grassland;
	};

	inline const FShelf Shelves[] = {
		{ ESolidStrongholdType::Dungeon, ESolidStrongholdSize::Meagre, ESolidBiome::Grassland },
		{ ESolidStrongholdType::Tower, ESolidStrongholdSize::Imperious, ESolidBiome::Grassland },
	};

	/** True when this stronghold names a shelf. */
	inline bool BiomeFor(const FSolidStronghold& Stronghold, ESolidBiome& OutBiome)
	{
		for (const FShelf& Shelf : Shelves)
		{
			if (Shelf.Type == Stronghold.Type && Shelf.Size == Stronghold.Size)
			{
				OutBiome = Shelf.Biome;
				return true;
			}
		}
		return false;
	}

	/** "MeagreDungeon" or "Meagre Dungeon": size, then type. */
	inline bool FromToken(const FString& Token, ESolidStrongholdType& OutType, ESolidStrongholdSize& OutSize)
	{
		FString Compact = Token;
		Compact.ReplaceInline(TEXT(" "), TEXT(""));
		if (Compact.IsEmpty())
		{
			return false;
		}
		for (const ESolidStrongholdSize Size : Sizes)
		{
			for (const ESolidStrongholdType Type : Types)
			{
				const FString Joined = FString(SizeName(Size)) + TypeName(Type);
				if (Compact.Equals(Joined, ESearchCase::IgnoreCase))
				{
					OutType = Type;
					OutSize = Size;
					return true;
				}
			}
		}
		return false;
	}

	/**
	 * A size name alone, such as "Humble" or "humble".
	 * "Humble Tower" and "MeagreDungeon" are stronghold tokens, not sizes.
	 */
	inline bool SizeFromToken(const FString& Token, ESolidStrongholdSize& Out)
	{
		const FString Compact = Token.TrimStartAndEnd();
		if (Compact.IsEmpty() || Compact.Contains(TEXT(" ")))
		{
			return false;
		}
		for (const ESolidStrongholdSize Size : Sizes)
		{
			if (Compact.Equals(SizeName(Size), ESearchCase::IgnoreCase))
			{
				Out = Size;
				return true;
			}
		}
		return false;
	}
}

/**
 * Where each stronghold meets the open world.
 * Pure logic — no actor spawning (safe for automation).
 * The dungeon interior is a separate visit; this only places the outside mouth.
 */
namespace SolidStrongholds
{
	/**
	 * How far the mouth stands from the shared cell edge, toward the grass (cm).
	 * Terrain points are 200 cm apart and the mountain shelf is the point on
	 * the cave side of that edge. 280 cm clears the slope so the sill sits on
	 * the grassland and the back of the frame meets the cliff.
	 */
	inline constexpr float FaceInsetCm = 280.f;

	inline constexpr float OpeningWidthCm = 380.f;
	inline constexpr float OpeningHeightCm = 420.f;
	inline constexpr float OpeningDepthCm = 240.f;
	/**
	 * Grass-facing face of the rock frame, in actor space (cm).
	 * Local +X faces the grass. The face sits toward the cliff so the actor
	 * origin, where the captain stands, is in front of the stone.
	 */
	inline constexpr float FrameFrontLocalX = -OpeningDepthCm * 0.5f;
	inline constexpr float FrameThicknessCm = 80.f;
	/** Lair mouth sits this far behind its frame (cm). */
	inline constexpr float MouthRecessCm = 16.f;
	/** The dungeon mouth sits this far inside the facing cell border. */
	inline constexpr float MouthBorderGapCm = 120.f;
	/** Side gap so the mouth does not share a face with the jambs. */
	inline constexpr float MouthGapCm = 6.f;

	inline FLinearColor RockColor()
	{
		return FLinearColor(0.30f, 0.28f, 0.26f);
	}

	inline FLinearColor MouthColor()
	{
		return FLinearColor(0.015f, 0.012f, 0.01f);
	}

	struct FEntrance
	{
		/** Stronghold marker. */
		FIntPoint TerrainPoint = FIntPoint::ZeroValue;
		/** The next terrain point north, which the mouth faces. */
		FIntPoint GrassPoint = FIntPoint::ZeroValue;
		/** Midpoint of the shared edge. */
		FVector2D EdgeXY = FVector2D::ZeroVector;
		/** Spawn point on the grass side of that edge. */
		FVector2D WorldXY = FVector2D::ZeroVector;
		/** Local +X faces the grassland. */
		float FacingYawDeg = 0.f;
	};

	/**
	 * North face of one stronghold marker. The door faces north.
	 * The working door is the company's active stronghold.
	 * A previous stronghold uses the same face for its exterior mesh.
	 * False when the north point is off the grid or the world points fail.
	 */
	bool MakeEntrance(
		const USolidWorldChart* WorldMap,
		FVector2D WorldMinXY,
		FVector2D WorldMaxXY,
		FIntPoint TerrainPoint,
		FEntrance& OutEntrance);

	/** The next terrain point north. The door faces that way. */
	struct FGrassFace
	{
		FIntPoint GrassPoint = FIntPoint::ZeroValue;
		float FacingYawDeg = 0.f;
	};

	bool FindGrassFace(
		const USolidWorldChart* WorldMap,
		FIntPoint TerrainPoint,
		FGrassFace& Out,
		FVector2D WorldMinXY = FVector2D(-1.f, -1.f),
		FVector2D WorldMaxXY = FVector2D(1.f, 1.f));
}

/**
 * Moving the company from the stronghold it has to a site.
 * A click lists sizes and types. A size is listed when it is unlocked.
 * While site restrictions apply, a size smaller than the company stronghold is listed and disabled.
 * The site marker does not pick the size. Confirm commits the selected size and type. Cancel and Esc leave.
 * The swap itself is immediate, so it does not show a progress bar.
 */
namespace SolidStrongholdTransition
{
	/** A pair the game will one day offer. Meagre Fortress, Meagre Tower, and Humble Tower are outside it. */
	bool IsFinalPair(const FSolidStronghold& Stronghold);

	/** A final pair that already has an interior. Meagre Dungeon, and an Average, Impressive, Grand, Stately, or Imperious tower. */
	bool IsBuilt(const FSolidStronghold& Stronghold);

	enum class EOffer : uint8
	{
		None,
		Choose,
	};

	/**
	 * Rows a click on a site stone may list.
	 * Sizes come first, then the types those sizes can build. Confirm and Cancel belong to the site page.
	 * While bStrongholdSiteRestrictions is set, a size smaller than the company stronghold stays and is disabled.
	 * None leaves the site as it is and does not ask.
	 */
	EOffer Consider(
		const USolidGameState& State,
		const FSolidStronghold* Active,
		TArray<FSolidStrongholdChoice>& OutChoices);

	bool Offers(
		const TArray<FSolidStrongholdChoice>& Choices,
		ESolidStrongholdSize Size,
		ESolidStrongholdType Type);

	bool AreNeighbors(const SolidStrongholdGrid::FHex& A, const SolidStrongholdGrid::FHex& B);

	/**
	 * Put the carried pieces on kept cells of one floor.
	 * A bed takes two neighbors. The fireplace and the chest take one cell each.
	 */
	bool PlaceOnFloor(
		TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Pieces,
		const TArray<SolidStrongholdGrid::FHex>& Hexes);

	/**
	 * The site becomes the company base.
	 * Pieces move off the stronghold the company leaves onto the new ground floor.
	 * That stronghold keeps an empty list and moves into PreviousStrongholds.
	 * Each piece carries its slots. The captain's pack stays with him.
	 * Returns false when the click would not have offered that size and type.
	 */
	bool Move(
		USolidCompany& Company,
		USolidGameState& State,
		FIntPoint SiteCell,
		ESolidStrongholdSize Size,
		ESolidStrongholdType Type);

	/** The company chest is open on the inventory page while the captain is inside the base that holds it. */
	bool CompanyChestOpen(
		const USolidGameState& State,
		const FSolidStronghold* Active,
		bool bInStronghold);
}

/** The stronghold site page. It owns whether it is open, the cursor, and the picked size and type. */
class FSolidStrongholdSite : public FSolidUiPanel
{
public:
	int32 GetIndex() const;
	int32 GetCount() const;
	FIntPoint GetCell() const;
	const TArray<FSolidStrongholdChoice>& GetChoices() const;
	ESolidStrongholdSize GetSize() const;
	ESolidStrongholdType GetType() const;
	ESolidStrongholdChoiceKind GetKind() const;
	bool IsConfirm() const;
	bool IsCancel() const;
	bool IsRowEnabled(const FSolidStrongholdChoice& Choice) const;

	void Open(FIntPoint Cell, const TArray<FSolidStrongholdChoice>& Choices);
	virtual void Close() override;
	void SetIndex(int32 Index);
	/** Up and Down stay in the size list, the type list, or the buttons. */
	virtual void Move(int32 Delta) override;
	/** Left and Right move between the size list, the type list, and the buttons. */
	virtual void MoveGroup(int32 Delta) override;
	/** A number key selects that row inside the current group. */
	void SelectNumber(int32 Ordinal);
	virtual void SelectNumberedOption(int32 Ordinal) override;
	/** 0 Confirm, 1 Cancel. */
	void SelectButton(int32 Button);
	/** True once after Confirm. The next ask clears it. */
	bool TakeConfirm();
	/** Cancel asks the manager to take the page down. Confirm enters the chosen stronghold. */
	virtual FSolidPanelResult Confirm(UWorld* LiveWorld) override;
	virtual bool HandlesOverlayClick() const override;
	virtual bool TakePendingConfirmClick() override;
	virtual bool ConfirmAfterSelect() override;

	virtual bool SelectAt(float X, float Y) override;

protected:
	virtual void BuildWidget() override;

private:
	void Rebuild();
	enum class EGroup : uint8
	{
		Size,
		Type,
		Button,
	};

	void ApplyCursor();
	void KeepType();
	void EnterGroup(EGroup Next);
	bool RowInGroup(const FSolidStrongholdChoice& Choice, EGroup Which) const;
	EGroup GroupOf(const FSolidStrongholdChoice& Choice) const;

	EGroup Group = EGroup::Size;
	int32 Index = 0;
	int32 Button = 0;
	FIntPoint Cell = FIntPoint::ZeroValue;
	TArray<FSolidStrongholdChoice> Choices;
	ESolidStrongholdSize PickedSize = ESolidStrongholdSize::Meagre;
	ESolidStrongholdType PickedType = ESolidStrongholdType::Dungeon;
	bool bConfirmChosen = false;
	TArray<TSharedPtr<SWidget>> ChoiceWidgets;
	TSharedPtr<SWidget> ConfirmButton;
	TSharedPtr<SWidget> CancelButton;
};
