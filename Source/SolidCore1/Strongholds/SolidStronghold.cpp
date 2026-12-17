#include "SolidStronghold.h"
#include "SolidCore1.h"
#include "SolidGameState.h"
#include "SolidGameInstance.h"
#include "Company/SolidCompany.h"
#include "Strongholds/Actors/SolidStrongholdExterior.h"
#include "Strongholds/Dungeon/SolidDungeon.h"
#include "Strongholds/Fortress/SolidFortress.h"
#include "Strongholds/Tower/SolidTower.h"
#include "Terrain/SolidTerrainMap.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "Terrain/SolidWorldChart.h"
#include "Engine/World.h"
#include "EngineUtils.h"

FSolidStronghold::FSolidStronghold(
	const ESolidStrongholdType InType,
	const ESolidStrongholdSize InSize,
	const FIntPoint InCell,
	const FVector2D InLocation)
	: Type(InType)
	, Size(InSize)
	, Cell(InCell)
	, Location(InLocation)
{
	Name = SolidStronghold::Label(*this);
}

TUniquePtr<FSolidStronghold> FSolidStronghold::Clone() const
{
	return MakeUnique<FSolidStronghold>(*this);
}

float FSolidStronghold::ExteriorYawDeg(const USolidWorldChart*, FVector2D, FVector2D) const
{
	return SolidStronghold::OrientationYawDeg(Orientation);
}

FVector2D FSolidStronghold::ExitStandXY() const
{
	const float YawRad = FMath::DegreesToRadians(SolidStronghold::OrientationYawDeg(Orientation));
	const FVector2D Forward(FMath::Cos(YawRad), FMath::Sin(YawRad));
	const FVector2D Left(-Forward.Y, Forward.X);
	return Location + Forward * ExitReachCm() + Left * ExitLateralCm();
}

void FSolidStronghold::RememberExit(const USolidWorldChart*, FVector2D, FVector2D)
{
}

FSolidNameSignPlace FSolidStronghold::NameSign() const
{
	FSolidNameSignPlace Place;
	Place.FrameEdgeCm = FVector(ExitReachCm(), 0.f, 0.f);
	Place.Outward = FVector2D(0.f, 1.f);
	Place.YawDeg = 0.f;
	return Place;
}

namespace SolidStronghold
{
	bool Place(
		FSolidStronghold& Stronghold,
		const USolidWorldChart& Chart,
		const FVector2D WorldMinXY,
		const FVector2D WorldMaxXY)
	{
		if (!Chart.IsLoaded())
		{
			return false;
		}
		FVector2D World = FVector2D::ZeroVector;
		if (!Chart.TerrainPointToWorld(Stronghold.Cell, WorldMinXY, WorldMaxXY, World))
		{
			return false;
		}
		Stronghold.Location = World;
		return true;
	}

	FString DefaultName(const FSolidStronghold& Stronghold)
	{
		if (Stronghold.Type == ESolidStrongholdType::Dungeon
			&& Stronghold.Size == ESolidStrongholdSize::Meagre)
		{
			USolidWorldChart* Chart = NewObject<USolidWorldChart>();
			FSolidWorldChartMark Mark;
			if (Chart
				&& Chart->LoadDefault()
				&& Chart->FindStrongholdMarker(ESolidStrongholdSize::Meagre, ESolidStrongholdType::Dungeon, Mark)
				&& Mark.TerrainPoint == Stronghold.Cell)
			{
				return FString(StartingStrongholdName);
			}
		}
		return Label(Stronghold);
	}

	TUniquePtr<FSolidStronghold> Make(
		const ESolidStrongholdType Type,
		const ESolidStrongholdSize Size,
		const FIntPoint Cell,
		const FVector2D InWorldXY)
	{
		TUniquePtr<FSolidStronghold> Stronghold = TypeOf(Type).Clone();
		Stronghold->Type = Type;
		Stronghold->Size = Size;
		Stronghold->Cell = Cell;
		Stronghold->Location = InWorldXY;
		Stronghold->Name = Label(*Stronghold);
		Stronghold->BindPlan();
		return Stronghold;
	}

	const FSolidStronghold& TypeOf(const ESolidStrongholdType Type)
	{
		switch (Type)
		{
		case ESolidStrongholdType::Dungeon:
			return FSolidDungeon::Instance();
		case ESolidStrongholdType::Fortress:
			return FSolidFortress::Instance();
		case ESolidStrongholdType::Tower:
			return FSolidTower::Instance();
		default:
			checkNoEntry();
			return FSolidDungeon::Instance();
		}
	}

	void SpawnStrongholds(
		UWorld* World,
		ASolidTerrainStreamer* Streamer,
		const TArray<FSolidStronghold*>& Company,
		const FActorSpawnParameters& SpawnParams,
		TArray<TObjectPtr<ASolidStrongholdExterior>>& Exteriors)
	{
		if (!World || !Streamer || !Streamer->GetTerrainMap() || !Streamer->GetTerrainMap()->IsBuilt())
		{
			return;
		}

		Exteriors.RemoveAll([](const TObjectPtr<ASolidStrongholdExterior>& Exterior)
		{
			return !IsValid(Exterior);
		});

		if (Exteriors.Num() == 0)
		{
			for (TActorIterator<ASolidStrongholdExterior> It(World); It; ++It)
			{
				Exteriors.Add(*It);
			}
		}

		USolidTerrainMap* Terrain = Streamer->GetTerrainMap();
		USolidWorldChart* Map = Terrain->GetWorldMap();
		const FVector2D WorldMin = Terrain->GetWorldMinXY();
		const FVector2D WorldMax = Terrain->GetWorldMaxXY();
		if (Exteriors.Num() == 0 && Map && Map->IsLoaded())
		{
			int32 Spawned = 0;
			for (FSolidStronghold* Stronghold : Company)
			{
				if (!Stronghold || !Place(*Stronghold, *Map, WorldMin, WorldMax))
				{
					continue;
				}
				Stronghold->RememberExit(Map, WorldMin, WorldMax);
				UClass* ExteriorClass = Stronghold->ExteriorClass();
				if (!ExteriorClass)
				{
					continue;
				}

				FVector SpawnLoc(Stronghold->Location.X, Stronghold->Location.Y, 0.f);
				const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
				SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;
				const FRotator Rotation(0.f, Stronghold->ExteriorYawDeg(Map, WorldMin, WorldMax), 0.f);
				AActor* SpawnedActor = World->SpawnActor(ExteriorClass, &SpawnLoc, &Rotation, SpawnParams);
				ASolidStrongholdExterior* Exterior = Cast<ASolidStrongholdExterior>(SpawnedActor);
				if (!Exterior)
				{
					continue;
				}

				Stronghold->ConfigureExterior(Exterior);
				Exteriors.Add(Exterior);
				++Spawned;
			}
			if (Spawned > 0)
			{
				UE_LOG(LogSolid, Warning, TEXT("Spawned %d stronghold exteriors"), Spawned);
			}
		}
	}
}

bool SolidStrongholds::MakeEntrance(
	const USolidWorldChart* WorldMap,
	const FVector2D WorldMinXY,
	const FVector2D WorldMaxXY,
	const FIntPoint TerrainPoint,
	FEntrance& OutEntrance)
{
	OutEntrance = FEntrance();
	if (!WorldMap || !WorldMap->IsLoaded())
	{
		return false;
	}

	FIntPoint GrassPoint = FIntPoint::ZeroValue;
	if (!WorldMap->OneTerrainPointNorthOf(TerrainPoint, GrassPoint))
	{
		return false;
	}

	FVector2D CaveXY = FVector2D::ZeroVector;
	FVector2D GrassXY = FVector2D::ZeroVector;
	if (!WorldMap->TerrainPointToWorld(TerrainPoint, WorldMinXY, WorldMaxXY, CaveXY)
		|| !WorldMap->TerrainPointToWorld(GrassPoint, WorldMinXY, WorldMaxXY, GrassXY))
	{
		return false;
	}

	OutEntrance.TerrainPoint = TerrainPoint;
	OutEntrance.GrassPoint = GrassPoint;
	OutEntrance.EdgeXY = (CaveXY + GrassXY) * 0.5f;
	const FVector2D TowardGrass = (GrassXY - CaveXY).GetSafeNormal();
	OutEntrance.WorldXY = OutEntrance.EdgeXY + TowardGrass * FaceInsetCm;
	OutEntrance.FacingYawDeg = FMath::RadiansToDegrees(FMath::Atan2(TowardGrass.Y, TowardGrass.X));
	return true;
}

bool SolidStrongholds::FindGrassFace(
	const USolidWorldChart* WorldMap,
	const FIntPoint TerrainPoint,
	FGrassFace& Out,
	const FVector2D WorldMinXY,
	const FVector2D WorldMaxXY)
{
	Out = FGrassFace();
	if (!WorldMap || !WorldMap->IsLoaded())
	{
		return false;
	}

	FIntPoint GrassPoint = FIntPoint::ZeroValue;
	if (!WorldMap->OneTerrainPointNorthOf(TerrainPoint, GrassPoint))
	{
		return false;
	}

	FVector2D Here = FVector2D::ZeroVector;
	FVector2D NorthXY = FVector2D::ZeroVector;
	if (!WorldMap->TerrainPointToWorld(TerrainPoint, WorldMinXY, WorldMaxXY, Here)
		|| !WorldMap->TerrainPointToWorld(GrassPoint, WorldMinXY, WorldMaxXY, NorthXY))
	{
		return false;
	}

	Out.GrassPoint = GrassPoint;
	const FVector2D TowardGrass = (NorthXY - Here).GetSafeNormal();
	Out.FacingYawDeg = FMath::RadiansToDegrees(FMath::Atan2(TowardGrass.Y, TowardGrass.X));
	return true;
}

bool SolidStrongholdTransition::IsFinalPair(const FSolidStronghold& Stronghold)
{
	if (Stronghold.Size == ESolidStrongholdSize::Meagre)
	{
		return Stronghold.Type == ESolidStrongholdType::Dungeon;
	}
	if (Stronghold.Size == ESolidStrongholdSize::Humble)
	{
		return Stronghold.Type == ESolidStrongholdType::Dungeon
			|| Stronghold.Type == ESolidStrongholdType::Fortress;
	}
	return true;
}

bool SolidStrongholdTransition::IsBuilt(const FSolidStronghold& Stronghold)
{
	return IsFinalPair(Stronghold)
		&& SolidStronghold::TypeOf(Stronghold.Type).Supported(Stronghold.Size);
}

SolidStrongholdTransition::EOffer SolidStrongholdTransition::Consider(
	const USolidGameState& State,
	const FSolidStronghold* Active,
	TArray<FSolidStrongholdChoice>& OutChoices)
{
	OutChoices.Reset();
	if (!Active)
	{
		return EOffer::None;
	}

	const int32 ActiveIndex = static_cast<int32>(Active->Size);
	for (const ESolidStrongholdSize Size : SolidStronghold::Sizes)
	{
		if (!SolidEvents::IsStrongholdSizeUnlocked(State, Size))
		{
			continue;
		}
		FSolidStrongholdChoice Choice;
		Choice.Kind = ESolidStrongholdChoiceKind::Size;
		Choice.Size = Size;
		Choice.bEnabled = !State.bStrongholdSiteRestrictions || static_cast<int32>(Size) >= ActiveIndex;
		OutChoices.Add(Choice);
	}
	if (OutChoices.Num() == 0)
	{
		return EOffer::None;
	}

	for (const ESolidStrongholdType Type : SolidStronghold::Types)
	{
		bool bSupports = false;
		for (const FSolidStrongholdChoice& SizeRow : OutChoices)
		{
			if (SizeRow.Kind == ESolidStrongholdChoiceKind::Size
				&& SolidStronghold::TypeOf(Type).Supported(SizeRow.Size))
			{
				bSupports = true;
				break;
			}
		}
		if (!bSupports)
		{
			continue;
		}
		FSolidStrongholdChoice Choice;
		Choice.Kind = ESolidStrongholdChoiceKind::Type;
		Choice.Type = Type;
		OutChoices.Add(Choice);
	}

	FSolidStrongholdChoice Confirm;
	Confirm.Kind = ESolidStrongholdChoiceKind::Confirm;
	OutChoices.Add(Confirm);
	FSolidStrongholdChoice Cancel;
	Cancel.Kind = ESolidStrongholdChoiceKind::Cancel;
	OutChoices.Add(Cancel);
	return EOffer::Choose;
}

bool SolidStrongholdTransition::Offers(
	const TArray<FSolidStrongholdChoice>& Choices,
	const ESolidStrongholdSize Size,
	const ESolidStrongholdType Type)
{
	bool bSize = false;
	for (const FSolidStrongholdChoice& Choice : Choices)
	{
		if (Choice.Kind == ESolidStrongholdChoiceKind::Size && Choice.Size == Size && Choice.bEnabled)
		{
			bSize = true;
			break;
		}
	}
	return bSize && SolidStronghold::TypeOf(Type).Supported(Size);
}

bool SolidStrongholdTransition::AreNeighbors(const SolidStrongholdGrid::FHex& A, const SolidStrongholdGrid::FHex& B)
{
	return FMath::IsNearlyEqual(
		FVector2D::Distance(A.Center, B.Center),
		SolidStrongholdGrid::FlatToFlatCm,
		15.f);
}

bool SolidStrongholdTransition::PlaceOnFloor(
	TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Pieces,
	const TArray<SolidStrongholdGrid::FHex>& Hexes)
{
	TArray<SolidStrongholdFurniture::FPlacedFurnishing> Next = Pieces;
	TArray<int32> Taken;
	for (SolidStrongholdFurniture::FPlacedFurnishing& Piece : Next)
	{
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Piece.ItemIndex);
		if (!Item)
		{
			return false;
		}

		if (Item->HexCount() >= 2)
		{
			int32 Anchor = INDEX_NONE;
			int32 Span = INDEX_NONE;
			for (int32 Index = 0; Index < Hexes.Num() && Anchor == INDEX_NONE; ++Index)
			{
				if (Taken.Contains(Index))
				{
					continue;
				}
				for (int32 Other = 0; Other < Hexes.Num(); ++Other)
				{
					if (Other == Index || Taken.Contains(Other) || !AreNeighbors(Hexes[Index], Hexes[Other]))
					{
						continue;
					}
					Anchor = Index;
					Span = Other;
					break;
				}
			}
			if (Anchor == INDEX_NONE)
			{
				return false;
			}
			Taken.Add(Anchor);
			Taken.Add(Span);
			const FVector2D Delta = Hexes[Span].Center - Hexes[Anchor].Center;
			Piece.Level = 0;
			Piece.X = Hexes[Anchor].Col;
			Piece.Y = Hexes[Anchor].Row;
			Piece.RotationDeg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		}
		else
		{
			int32 Anchor = INDEX_NONE;
			for (int32 Index = 0; Index < Hexes.Num(); ++Index)
			{
				if (!Taken.Contains(Index))
				{
					Anchor = Index;
					break;
				}
			}
			if (Anchor == INDEX_NONE)
			{
				return false;
			}
			Taken.Add(Anchor);
			Piece.Level = 0;
			Piece.X = Hexes[Anchor].Col;
			Piece.Y = Hexes[Anchor].Row;
			Piece.RotationDeg = 0.f;
		}
	}

	Pieces = Next;
	return true;
}

bool SolidStrongholdTransition::Move(
	USolidCompany& Company,
	USolidGameState& State,
	const FIntPoint SiteCell,
	const ESolidStrongholdSize Size,
	const ESolidStrongholdType Type)
{
	TArray<FSolidStrongholdChoice> Choices;
	if (Consider(State, Company.GetStronghold(), Choices) != EOffer::Choose || !Offers(Choices, Size, Type))
	{
		return false;
	}

	const FSolidStronghold* Current = Company.GetStronghold();
	const ESolidStrongholdSize PreviousSize = Current ? Current->Size : Size;
	const ESolidStrongholdType PreviousType = Current ? Current->Type : Type;
	const FString PreviousName = Current ? Current->Name : FString();

	TArray<SolidStrongholdGrid::FHex> Hexes;
	SolidStronghold::TypeOf(Type).CollectGroundHexes(Size, Hexes);

	FSolidStronghold* Leaving = Company.GetStronghold();
	TArray<SolidStrongholdFurniture::FPlacedFurnishing> Moved = Leaving ? Leaving->Furnishings : TArray<SolidStrongholdFurniture::FPlacedFurnishing>();
	if (Hexes.Num() > 0 && !PlaceOnFloor(Moved, Hexes))
	{
		return false;
	}

	const FString Chosen = (Leaving && Leaving->Name != SolidStronghold::DefaultName(*Leaving))
		? Leaving->Name
		: FString();
	if (Leaving)
	{
		Leaving->Furnishings.Reset();
	}
	State.PreviousStrongholds.Add(Company.TakeStronghold());
	Company.SetStronghold(SolidStronghold::Make(
		Type,
		Size,
		SiteCell,
		FVector2D::ZeroVector));
	if (FSolidStronghold* Next = Company.GetStronghold())
	{
		Next->Furnishings = MoveTemp(Moved);
		if (!Chosen.IsEmpty())
		{
			Next->Name = Chosen;
		}
	}
	if (!State.StrongholdId.IsEmpty())
	{
		if (USolidGameInstance* Game = Cast<USolidGameInstance>(State.GetOuter()))
		{
			const FString NextName = Company.GetStronghold() ? Company.GetStronghold()->Name : FString();
			FString Fields;
			if (PreviousName != NextName && !NextName.IsEmpty())
			{
				Fields += FString::Printf(TEXT("\"name\":\"%s\""), *NextName);
			}
			if (PreviousSize != Size)
			{
				if (!Fields.IsEmpty())
				{
					Fields += TEXT(",");
				}
				Fields += FString::Printf(TEXT("\"size\":\"%s\""), SolidStronghold::SizeName(Size));
			}
			if (PreviousType != Type)
			{
				if (!Fields.IsEmpty())
				{
					Fields += TEXT(",");
				}
				Fields += FString::Printf(TEXT("\"type\":\"%s\""), SolidStronghold::TypeName(Type));
			}
			if (!Fields.IsEmpty())
			{
				Game->PatchStronghold(FString::Printf(TEXT("{%s}"), *Fields));
			}
		}
	}
	return true;
}

SolidStrongholdFurniture::FPlacedFurnishing* FSolidStronghold::StorageAt(const int32 Index)
{
	return const_cast<SolidStrongholdFurniture::FPlacedFurnishing*>(
		static_cast<const FSolidStronghold*>(this)->StorageAt(Index));
}

const SolidStrongholdFurniture::FPlacedFurnishing* FSolidStronghold::StorageAt(const int32 Index) const
{
	if (Index < 0)
	{
		return nullptr;
	}
	int32 Seen = 0;
	for (const SolidStrongholdFurniture::FPlacedFurnishing& Piece : Furnishings)
	{
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Piece.ItemIndex);
		if (!Item || !Item->IsStorage())
		{
			continue;
		}
		if (Seen == Index)
		{
			return &Piece;
		}
		++Seen;
	}
	return nullptr;
}

int32 FSolidStronghold::StorageCount() const
{
	int32 Seen = 0;
	for (const SolidStrongholdFurniture::FPlacedFurnishing& Piece : Furnishings)
	{
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Piece.ItemIndex);
		if (Item && Item->IsStorage())
		{
			++Seen;
		}
	}
	return Seen;
}

int32 FSolidStronghold::StorageIndex(const SolidStrongholdFurniture::FPlacedFurnishing& Piece) const
{
	const SolidStrongholdFurniture::FItem* Kind = SolidStrongholdFurniture::ItemAt(Piece.ItemIndex);
	if (!Kind || !Kind->IsStorage())
	{
		return INDEX_NONE;
	}
	int32 Seen = 0;
	for (const SolidStrongholdFurniture::FPlacedFurnishing& Placed : Furnishings)
	{
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Placed.ItemIndex);
		if (!Item || !Item->IsStorage())
		{
			continue;
		}
		if (Placed.ItemIndex == Piece.ItemIndex
			&& Placed.Level == Piece.Level
			&& Placed.X == Piece.X
			&& Placed.Y == Piece.Y)
		{
			return Seen;
		}
		++Seen;
	}
	return INDEX_NONE;
}

bool SolidStrongholdTransition::CompanyChestOpen(
	const USolidGameState& State,
	const FSolidStronghold* Active,
	const bool bInStronghold)
{
	if (!bInStronghold || !Active)
	{
		return false;
	}
	bool bHasChest = false;
	for (const SolidStrongholdFurniture::FPlacedFurnishing& Piece : Active->Furnishings)
	{
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Piece.ItemIndex);
		if (Item && Item->IsStorage())
		{
			bHasChest = true;
			break;
		}
	}
	if (!bHasChest)
	{
		return false;
	}
	return Active->AcceptsEnter(State, Active, Active->Cell);
}
