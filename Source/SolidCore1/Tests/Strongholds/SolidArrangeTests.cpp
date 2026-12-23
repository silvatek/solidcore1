#include "CoreMinimal.h"
#include "Company/SolidCompany.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "SolidGameInstance.h"
#include "SolidGameMode.h"
#include "Strongholds/Dungeon/SolidDungeonInterior.h"
#include "Strongholds/Dungeon/SolidDungeonLevel.h"
#include "Strongholds/Fortress/Actors/SolidFortressInterior.h"
#include "Strongholds/Fortress/SolidFortress.h"
#include "Strongholds/Furnishings/SolidFurnishings.h"
#include "Strongholds/Furnishings/SolidArrangeSign.h"
#include "Strongholds/Furnishings/SolidStrongholdGrid.h"
#include "Strongholds/SolidStronghold.h"
#include "Strongholds/Tower/Actors/SolidTowerInterior.h"
#include "Strongholds/Tower/SolidTower.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	void HoverCell(
		FSolidFurnishings& Panel,
		const TArray<SolidStrongholdGrid::FHex>& Hexes,
		const int32 Col,
		const int32 Row)
	{
		if (const SolidStrongholdGrid::FHex* Hex = SolidStrongholdFurniture::FindCell(Hexes, Col, Row))
		{
			Panel.UpdateArrangePointer(
				FVector(Hex->Center.X, Hex->Center.Y, 400.f),
				FVector(0.f, 0.f, -1.f),
				true);
			return;
		}
		Panel.UpdateArrangePointer(FVector(8000.f, 8000.f, 400.f), FVector(0.f, 0.f, -1.f), true);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidArrangeModeTest,
	"SolidCore1.Stronghold.Arrange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidArrangeModeTest::RunTest(const FString& Parameters)
{
	FSolidFurnishings Arrange;
	FSolidFurnishings::FContext OpenWorld;
	OpenWorld.bInStronghold = false;
	TestFalse(TEXT("backslash does nothing in the open world"), Arrange.Toggle(OpenWorld));
	TestFalse(TEXT("the mode stays off outside"), Arrange.IsOn());

	FSolidFurnishings::FContext Stronghold;
	Stronghold.bInStronghold = true;
	TestTrue(TEXT("backslash turns the mode on in a stronghold"), Arrange.Toggle(Stronghold));
	TestTrue(TEXT("the mode is on"), Arrange.IsOn());

	FSolidFurnishings::FContext Overlay;
	Overlay.bInStronghold = true;
	Overlay.bOverlay = true;
	TestFalse(TEXT("an overlay does not turn the mode off"), Arrange.Toggle(Overlay));
	TestTrue(TEXT("the mode stays on under an overlay"), Arrange.IsOn());

	TestFalse(TEXT("the open world does not turn the mode off"), Arrange.Toggle(OpenWorld));
	TestTrue(TEXT("leaving is what ends it"), Arrange.IsOn());

	Arrange.Leave();
	TestFalse(TEXT("leave draws the mode off"), Arrange.IsOn());
	Arrange.Leave();
	TestFalse(TEXT("leave again stays off"), Arrange.IsOn());

	TestFalse(TEXT("an overlay does not turn the mode on"), Arrange.Toggle(Overlay));
	TestFalse(TEXT("the mode stays off under an overlay"), Arrange.IsOn());

	TestTrue(TEXT("backslash turns it on again"), Arrange.Toggle(Stronghold));
	TestTrue(TEXT("backslash turns it off"), Arrange.Toggle(Stronghold));
	TestFalse(TEXT("the mode is off"), Arrange.IsOn());

	TestEqual(
		TEXT("the plate reads Arrange furniture"),
		FString(FSolidArrangeSign::Label()),
		FString(TEXT("Arrange furniture")));
	TestEqual(
		TEXT("arrange mode reads Done arranging"),
		FString(FSolidArrangeSign::DoneLabel()),
		FString(TEXT("Done arranging")));

	const FSolidArrangeSign Cave = FSolidArrangeSign::ForCave();
	TestTrue(TEXT("the cave has a plate"), Cave.IsPresent());
	TestTrue(TEXT("the cave plate faces into the room"), FMath::IsNearlyEqual(Cave.YawDeg(), 180.f, 0.01f));
	TestTrue(TEXT("the cave plate sits at shoulder height"), FMath::IsNearlyEqual(Cave.Location().Z, 150.f, 0.01f));

	const FVector2D East = SolidStrongholdGrid::HexCenter(2, 0, SolidDungeonLevel::MeagreOrigin());
	TestTrue(TEXT("the cave plate is on the east side of its hex"), Cave.Location().X > East.X);
	TestTrue(
		TEXT("the cave plate stands inside the east flat"),
		Cave.Location().X < East.X + SolidStrongholdGrid::FlatToFlatCm * 0.5f);
	const FVector2D Mouth = SolidDungeonLevel::MeagreMouthMidpoint();
	TestTrue(
		TEXT("the cave plate is clear of the mouth"),
		FVector2D::Distance(FVector2D(Cave.Location().X, Cave.Location().Y), Mouth) > SolidDungeonLevel::DoorwayWidthCm);

	const FVector CaveForward = FRotator(0.f, Cave.YawDeg(), 0.f).Vector();
	TestTrue(TEXT("yaw 180 looks west, into the cave"), CaveForward.X < -0.9f);

	TArray<FSolidArrangeSign::FStroke> Strokes;
	Cave.CollectStrokes(Strokes);
	TestTrue(TEXT("the words are stroked"), Strokes.Num() > 80);
	const FVector Plate = Cave.PlateSizeCm();
	const float CornerCm = SolidDungeonLevel::ShellCm * 0.35f * 0.5f;
	const float OpenFaceCm = SolidStrongholdGrid::SideCm() - CornerCm * 2.f;
	TestTrue(TEXT("the cave plate clears the corner rocks"), Plate.Y <= OpenFaceCm + 0.05f);
	bool bInside = true;
	bool bProud = true;
	float MinZ = TNumericLimits<float>::Max();
	float MaxZ = TNumericLimits<float>::Lowest();
	float MaxAbsY = 0.f;
	for (const FSolidArrangeSign::FStroke& Stroke : Strokes)
	{
		const float HalfY = Stroke.SizeCm.Y * 0.5f;
		const float HalfZ = Stroke.SizeCm.Z * 0.5f;
		bInside = bInside
			&& FMath::Abs(Stroke.CenterCm.Y) + HalfY <= Plate.Y * 0.5f + 0.05f
			&& FMath::Abs(Stroke.CenterCm.Z) + HalfZ <= Plate.Z * 0.5f + 0.05f;
		bProud = bProud && Stroke.CenterCm.X > 0.f;
		MinZ = FMath::Min(MinZ, Stroke.CenterCm.Z);
		MaxZ = FMath::Max(MaxZ, Stroke.CenterCm.Z);
		MaxAbsY = FMath::Max(MaxAbsY, FMath::Abs(Stroke.CenterCm.Y) + HalfY);
	}
	TestTrue(TEXT("the strokes stay inside the plate"), bInside);
	TestTrue(TEXT("the words keep cream on both sides"), MaxAbsY <= Plate.Y * 0.5f - 6.f);
	TestTrue(
		TEXT("the words clear the corner rocks"),
		MaxAbsY < SolidStrongholdGrid::SideCm() * 0.5f - CornerCm);
	TestTrue(TEXT("the strokes stand proud of the plate, into the room"), bProud);
	TestTrue(TEXT("the two lines sit one above the other"), MinZ < 0.f && MaxZ > 0.f);

	TArray<FSolidArrangeSign::FStroke> DoneStrokes;
	Cave.CollectStrokes(DoneStrokes, true);
	TestTrue(TEXT("Done arranging is stroked"), DoneStrokes.Num() > 80);
	TestNotEqual(TEXT("Done arranging is not the resting words"), DoneStrokes.Num(), Strokes.Num());
	bool bDoneInside = true;
	float DoneMinZ = TNumericLimits<float>::Max();
	float DoneMaxZ = TNumericLimits<float>::Lowest();
	float DoneMaxAbsY = 0.f;
	for (const FSolidArrangeSign::FStroke& Stroke : DoneStrokes)
	{
		const float HalfY = Stroke.SizeCm.Y * 0.5f;
		const float HalfZ = Stroke.SizeCm.Z * 0.5f;
		bDoneInside = bDoneInside
			&& FMath::Abs(Stroke.CenterCm.Y) + HalfY <= Plate.Y * 0.5f + 0.05f
			&& FMath::Abs(Stroke.CenterCm.Z) + HalfZ <= Plate.Z * 0.5f + 0.05f;
		DoneMinZ = FMath::Min(DoneMinZ, Stroke.CenterCm.Z);
		DoneMaxZ = FMath::Max(DoneMaxZ, Stroke.CenterCm.Z);
		DoneMaxAbsY = FMath::Max(DoneMaxAbsY, FMath::Abs(Stroke.CenterCm.Y) + HalfY);
	}
	TestTrue(TEXT("Done arranging stays inside the plate"), bDoneInside);
	TestTrue(TEXT("Done arranging keeps cream on both sides"), DoneMaxAbsY <= Plate.Y * 0.5f - 6.f);
	TestTrue(TEXT("Done arranging is two lines"), DoneMinZ < 0.f && DoneMaxZ > 0.f);

	const FIntPoint OriginCell = FIntPoint::ZeroValue;
	const TUniquePtr<FSolidStronghold> Owned = SolidStronghold::Make(
		ESolidStrongholdType::Tower,
		ESolidStrongholdSize::Average,
		OriginCell,
		FVector2D::ZeroVector);
	TestNotNull(TEXT("an Average tower"), Owned.Get());
	const SolidStronghold::FSolidTower* Tower = static_cast<const SolidStronghold::FSolidTower*>(Owned.Get());
	if (!Tower)
	{
		return false;
	}

	const FSolidArrangeSign TowerPlate = FSolidArrangeSign::ForTowerFloor(*Tower, 0);
	TestTrue(
		TEXT("a tower plate keeps the full letter size"),
		TowerPlate.PlateSizeCm().Y > Cave.PlateSizeCm().Y);
	TestFalse(TEXT("a floor below the tower has no plate"), FSolidArrangeSign::ForTowerFloor(*Tower, -1).IsPresent());
	TestFalse(
		TEXT("a floor above the tower has no plate"),
		FSolidArrangeSign::ForTowerFloor(*Tower, Tower->FloorCount()).IsPresent());

	for (int32 Floor = 0; Floor < Tower->FloorCount(); ++Floor)
	{
		const FSolidArrangeSign Sign = FSolidArrangeSign::ForTowerFloor(*Tower, Floor);
		TestTrue(*FString::Printf(TEXT("floor %d has a plate"), Floor), Sign.IsPresent());
		if (!Sign.IsPresent())
		{
			continue;
		}

		const FVector Location = Sign.Location();
		TestTrue(
			TEXT("the plate is at the floor-number height"),
			FMath::IsNearlyEqual(Location.Z, Tower->FloorZCm(Floor) + SolidStronghold::FloorSignLiftCm, 0.1f));

		const FVector2D Radial(Location.X, Location.Y);
		const FVector2D Inward = -Radial.GetSafeNormal();
		const FVector Forward = FRotator(0.f, Sign.YawDeg(), 0.f).Vector();
		TestTrue(
			TEXT("the plate faces the center of the tower"),
			FVector2D::DotProduct(FVector2D(Forward.X, Forward.Y), Inward) > 0.9f);

		const float DoorDot = FVector2D::DotProduct(Radial.GetSafeNormal(), Tower->DoorOutward());
		TestTrue(TEXT("the plate is clear of the door"), DoorDot < 0.25f);

		const SolidStronghold::FSolidFloorSign Number = SolidStronghold::FloorSignFor(Tower->Plan(), Floor);
		if (Number.IsPresent())
		{
			TestTrue(
				TEXT("the plate is clear of the floor number"),
				FVector::Dist(Location, Number.Location()) > 80.f);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidArrangePlateTest,
	"SolidCore1.Stronghold.ArrangePlate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidArrangePlateTest::RunTest(const FString& Parameters)
{
	ASolidDungeonInterior* Cave = NewObject<ASolidDungeonInterior>();
	TestNotNull(TEXT("cave"), Cave);
	if (!Cave)
	{
		return false;
	}
	Cave->BuildVisuals();

	UStaticMeshComponent* Plate = Cave->GetArrangePlate();
	UInstancedStaticMeshComponent* CaveLetters = Cave->GetArrangeLetters();
	TestNotNull(TEXT("cave plate"), Plate);
	TestNotNull(TEXT("cave letters"), CaveLetters);
	if (!Plate || !CaveLetters)
	{
		return false;
	}

	UStaticMesh* PlateMesh = Plate->GetStaticMesh();
	TestNotNull(TEXT("cave plate mesh"), PlateMesh);
	TestTrue(TEXT("the words are instanced"), CaveLetters->GetInstanceCount() > 80);
	const int32 LetterCount = CaveLetters->GetInstanceCount();
	Cave->SetArrangeSignDone(true);
	TestTrue(TEXT("Done arranging is instanced"), CaveLetters->GetInstanceCount() > 80);
	TestNotEqual(TEXT("Done arranging replaces the resting words"), CaveLetters->GetInstanceCount(), LetterCount);
	Cave->SetArrangeSignDone(false);
	TestEqual(TEXT("leaving the mode restores Arrange furniture"), CaveLetters->GetInstanceCount(), LetterCount);
	Cave->BuildVisuals();
	TestEqual(TEXT("a second build does not stack the letters"), CaveLetters->GetInstanceCount(), LetterCount);
	TestTrue(TEXT("the plate is a pointer query"), Plate->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
	TestTrue(TEXT("the plate ignores the captain"), Plate->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
	TestTrue(TEXT("the plate takes the pointer"), Plate->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);
	TestEqual(TEXT("the cave has one plate"), Cave->ArrangeSignCount(), 1);

	const FIntPoint OriginCell = FIntPoint::ZeroValue;
	const TUniquePtr<FSolidStronghold> Owned = SolidStronghold::Make(
		ESolidStrongholdType::Tower,
		ESolidStrongholdSize::Average,
		OriginCell,
		FVector2D::ZeroVector);
	const SolidStronghold::FSolidTower* Tower = static_cast<const SolidStronghold::FSolidTower*>(Owned.Get());
	TestNotNull(TEXT("tower"), Tower);
	if (!Tower)
	{
		return false;
	}

	ASolidTowerInterior* Interior = NewObject<ASolidTowerInterior>();
	TestNotNull(TEXT("tower interior"), Interior);
	if (!Interior)
	{
		return false;
	}
	Interior->SetTower(*Tower);
	Interior->BuildVisuals();
	Interior->BuildVisuals();
	TestEqual(TEXT("each floor has a plate"), Interior->ArrangeSignCount(), Tower->FloorCount());
	for (int32 Index = 0; Index < Interior->ArrangeSignCount(); ++Index)
	{
		UStaticMeshComponent* FloorPlate = Interior->GetArrangeSignPlate(Index);
		TestNotNull(TEXT("floor plate"), FloorPlate);
		if (!FloorPlate)
		{
			continue;
		}
		TestTrue(
			TEXT("a floor plate is a pointer query"),
			FloorPlate->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
		TestTrue(
			TEXT("a floor plate ignores the captain"),
			FloorPlate->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
	}
	UInstancedStaticMeshComponent* TowerLetters = Interior->GetArrangeLetters();
	TestNotNull(TEXT("tower letters"), TowerLetters);
	if (TowerLetters)
	{
		const int32 TowerLetterCount = TowerLetters->GetInstanceCount();
		TestTrue(TEXT("each floor's words are instanced"), TowerLetterCount > 80 * Tower->FloorCount());
		Interior->SetArrangeSignDone(true);
		TestTrue(
			TEXT("each floor reads Done arranging"),
			TowerLetters->GetInstanceCount() > 80 * Tower->FloorCount());
		TestNotEqual(
			TEXT("Done arranging replaces each floor"),
			TowerLetters->GetInstanceCount(),
			TowerLetterCount);
		Interior->SetArrangeSignDone(false);
		TestEqual(
			TEXT("leaving the mode restores each floor"),
			TowerLetters->GetInstanceCount(),
			TowerLetterCount);
	}

	const FIntPoint FortCell(4, 5);
	TUniquePtr<FSolidStronghold> Humble = SolidStronghold::Make(
		ESolidStrongholdType::Fortress,
		ESolidStrongholdSize::Humble,
		FortCell,
		FVector2D::ZeroVector);
	const SolidStronghold::FSolidFortress& Fort = static_cast<const SolidStronghold::FSolidFortress&>(*Humble);
	const FSolidArrangeSign Yard = FSolidArrangeSign::ForFortress(Fort);
	TestTrue(TEXT("the fortress yard has a plate"), Yard.IsPresent());
	const FVector Forward = FRotator(0.f, Yard.YawDeg(), 0.f).Vector();
	TestTrue(
		TEXT("the fortress plate faces into the yard"),
		FVector2D::DotProduct(FVector2D(Forward.X, Forward.Y), FVector2D(0.f, -1.f)) > 0.9f);
	const float Width = Fort.OuterWidthCm();
	const float Depth = Fort.OuterDepthCm();
	const float Wall = FSolidStronghold::WallCm;
	const float EastFace = Width * 0.5f - Wall;
	const FVector PlateCenter = Yard.PlateLocation();
	TestTrue(
		TEXT("the fortress plate sits on the east wall"),
		FMath::IsNearlyEqual(PlateCenter.Y + Yard.PlateSizeCm().X * 0.5f, EastFace, 0.1f));
	const float PlanY = Depth * 0.5f - PlateCenter.X;
	const SolidStronghold::FSolidFortressBuilding* NorthGap = nullptr;
	for (const SolidStronghold::FSolidFortressBuilding& One : Fort.Buildings)
	{
		if (One.Floors.Num() == 0 && (NorthGap == nullptr || One.InnerMinCm.Y > NorthGap->InnerMinCm.Y))
		{
			NorthGap = &One;
		}
	}
	TestNotNull(TEXT("Humble has a north gap"), NorthGap);
	const float YardSouth = NorthGap ? NorthGap->InnerMinCm.Y : 0.f;
	const float YardNorth = NorthGap ? NorthGap->InnerMinCm.Y + NorthGap->DepthCm() : Depth - Wall;
	TestTrue(TEXT("the fortress plate is in the yard"), NorthGap && PlanY > YardSouth + 1.f && PlanY < YardNorth - 1.f);
	TestTrue(
		TEXT("the fortress plate is clear of the gate"),
		FMath::Abs(PlateCenter.Y) > FSolidStronghold::OpeningCm);

	ASolidFortressInterior* FortInterior = NewObject<ASolidFortressInterior>();
	TestNotNull(TEXT("fortress interior"), FortInterior);
	if (FortInterior)
	{
		FortInterior->SetFortress(Fort);
		FortInterior->BuildVisuals();
		TestEqual(TEXT("the fortress has one plate"), FortInterior->ArrangeSignCount(), 1);
		UStaticMeshComponent* FortPlate = FortInterior->GetArrangeSignPlate(0);
		UInstancedStaticMeshComponent* FortLetters = FortInterior->GetArrangeLetters();
		TestNotNull(TEXT("fortress plate"), FortPlate);
		TestNotNull(TEXT("fortress letters"), FortLetters);
		if (FortPlate && FortLetters)
		{
			TestTrue(
				TEXT("the fortress plate is a pointer query"),
				FortPlate->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
			TestTrue(
				TEXT("the fortress plate ignores the captain"),
				FortPlate->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
			const int32 FortLetterCount = FortLetters->GetInstanceCount();
			TestTrue(TEXT("the fortress words are instanced"), FortLetterCount > 80);
			FortInterior->SetArrangeSignDone(true);
			TestNotEqual(
				TEXT("Done arranging replaces the fortress words"),
				FortLetters->GetInstanceCount(),
				FortLetterCount);
			FortInterior->SetArrangeSignDone(false);
			TestEqual(
				TEXT("leaving the mode restores the fortress words"),
				FortLetters->GetInstanceCount(),
				FortLetterCount);
			FortInterior->BuildVisuals();
			TestEqual(
				TEXT("a second fortress build does not stack the letters"),
				FortLetters->GetInstanceCount(),
				FortLetterCount);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidArrangePlaceTest,
	"SolidCore1.Stronghold.ArrangePlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidArrangePlaceTest::RunTest(const FString& Parameters)
{
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing> Starters = SolidStrongholdFurniture::StartingFurnishings();
	TestEqual(TEXT("a new game still has three pieces"), Starters.Num(), 3);
	if (Starters.Num() == 3)
	{
		TestEqual(TEXT("the fireplace starts on (2, 0)"), Starters[0].X, 2);
		TestEqual(TEXT("the fireplace starts on row 0"), Starters[0].Y, 0);
		TestEqual(TEXT("the bed starts on (0, -1)"), Starters[1].X, 0);
		TestEqual(TEXT("the bed starts on row -1"), Starters[1].Y, -1);
		TestEqual(TEXT("the chest starts on (2, 1)"), Starters[2].X, 2);
		TestEqual(TEXT("the chest starts on row 1"), Starters[2].Y, 1);
		TestTrue(TEXT("the starters face the first way"), Starters[0].RotationDeg == 0.f
			&& Starters[1].RotationDeg == 0.f && Starters[2].RotationDeg == 0.f);
	}

	TArray<SolidStrongholdGrid::FHex> Hexes;
	SolidDungeonLevel::CollectMeagreHexes(Hexes);
	const SolidStrongholdGrid::FCell Entrance = SolidDungeonLevel::MeagreEntranceCell();
	const SolidStrongholdGrid::FCell Captain = SolidDungeonLevel::MeagreCaptainCell();

	auto OpenCave = [&](FSolidFurnishings& Arrange)
	{
		FSolidFurnishings::FContext Context;
		Context.bInStronghold = true;
		Arrange.Toggle(Context);
		Arrange.Open(Starters, Hexes, Entrance, true, Captain, true, 0.f);
	};

	FSolidFurnishings Arrange;
	OpenCave(Arrange);
	TestTrue(TEXT("the mode is on for the floor"), Arrange.IsOn());
	TestEqual(TEXT("wheel up is one facing, the same way as Q"), FSolidFurnishings::WheelSteps(1.f), 1);
	TestEqual(TEXT("wheel down is the other way, the same as E"), FSolidFurnishings::WheelSteps(-1.f), -1);
	TestEqual(TEXT("a quiet wheel does not turn"), FSolidFurnishings::WheelSteps(0.f), 0);
	TestEqual(TEXT("a wheel spike stays within three facings"), FSolidFurnishings::WheelSteps(4.f), 3);

	HoverCell(Arrange, Hexes, 2, 0);
	TestEqual(TEXT("the fireplace hex names the fireplace"), FString(Arrange.ArrangeHoverName()), FString(TEXT("Fireplace")));
	const SolidStrongholdGrid::FHex* BedSpan = Arrange.PieceAt(1).SpanCell(Hexes);
	TestNotNull(TEXT("the bed has a second hex"), BedSpan);
	if (BedSpan)
	{
		HoverCell(Arrange, Hexes, BedSpan->Col, BedSpan->Row);
		TestEqual(TEXT("the bed's second hex names the bed"), FString(Arrange.ArrangeHoverName()), FString(TEXT("Bed")));
	}
	HoverCell(Arrange, Hexes, 1, 0);
	TestTrue(TEXT("an empty hex has no name"), FString(Arrange.ArrangeHoverName()).IsEmpty());
	Arrange.UpdateArrangePointer(FVector::ZeroVector, FVector::ZeroVector, false);
	TestTrue(TEXT("no hover has no name"), FString(Arrange.ArrangeHoverName()).IsEmpty());
	HoverCell(Arrange, Hexes, 9, 9);
	TestTrue(TEXT("a cell off the floor has no name"), FString(Arrange.ArrangeHoverName()).IsEmpty());

	HoverCell(Arrange, Hexes, 1, 0);
	Arrange.ConfirmArrangeFurniture();
	TestFalse(TEXT("nothing was lifted"), Arrange.IsHoldingFurnishing());
	TestTrue(TEXT("an empty hex opens the browser"), Arrange.MoveFurnishingBrowser(1));
	TestTrue(TEXT("the browser returns to the first row"), Arrange.MoveFurnishingBrowser(-1));
	HoverCell(Arrange, Hexes, Entrance.Col, Entrance.Row);
	Arrange.ConfirmArrangeFurniture();
	TestFalse(TEXT("the entrance lifts nothing"), Arrange.IsHoldingFurnishing());
	HoverCell(Arrange, Hexes, Captain.Col, Captain.Row);
	Arrange.ConfirmArrangeFurniture();
	TestFalse(TEXT("the captain's hex lifts nothing"), Arrange.IsHoldingFurnishing());
	HoverCell(Arrange, Hexes, 1, -2);
	Arrange.ConfirmArrangeFurniture();
	TestFalse(TEXT("another empty hex lifts nothing"), Arrange.IsHoldingFurnishing());
	TestTrue(TEXT("esc closes the browser"), Arrange.PutBackArrangeFurniture());
	TestTrue(TEXT("esc leaves the mode on"), Arrange.IsOn());
	Arrange.TurnArrangeFurniture(1);
	TestTrue(TEXT("Q does nothing until a piece is held"), Arrange.PieceAt(0).RotationDeg == 0.f);

	SolidStrongholdFurniture::FPlacedFurnishing FireplaceOnBed = Starters[0];
	FireplaceOnBed.X = 0;
	FireplaceOnBed.Y = -1;
	TestFalse(TEXT("the bed's hex is taken"), Arrange.CanPlace(FireplaceOnBed));

	HoverCell(Arrange, Hexes, 0, -1);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("one piece is held"), Arrange.IsHoldingFurnishing());
	TestEqual(TEXT("the held bed keeps its name"), FString(Arrange.ArrangeHoverName()), FString(TEXT("Bed")));
	TestTrue(TEXT("the bed's old hex is empty while it is held"), Arrange.CanPlace(FireplaceOnBed));

	for (int32 Step = 0; Step < 6; ++Step)
	{
		Arrange.TurnArrangeFurniture(1);
	}
	TestTrue(TEXT("six steps land on the starting facing"), FMath::IsNearlyEqual(Arrange.HeldFurnishingRotationDeg(), 0.f, 0.01f));
	Arrange.TurnArrangeFurniture(FSolidFurnishings::WheelSteps(1.f));
	TestTrue(TEXT("wheel up matches Q"), FMath::IsNearlyEqual(Arrange.HeldFurnishingRotationDeg(), FSolidFurnishings::FacingDeg, 0.01f));
	Arrange.TurnArrangeFurniture(FSolidFurnishings::WheelSteps(-1.f));
	TestTrue(TEXT("wheel down matches E"), FMath::IsNearlyEqual(Arrange.HeldFurnishingRotationDeg(), 0.f, 0.01f));

	HoverCell(Arrange, Hexes, 0, 0);
	Arrange.TurnArrangeFurniture(3);
	SolidStrongholdFurniture::FPlacedFurnishing Ghost;
	Ghost = Arrange.PieceAt(1);
	Ghost.X = 0;
	Ghost.Y = 0;
	Ghost.RotationDeg = Arrange.HeldFurnishingRotationDeg();
	TestFalse(TEXT("a bed on the captain's hex is refused"), Arrange.CanPlace(Ghost));
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("the bed stays held"), Arrange.IsHoldingFurnishing());

	HoverCell(Arrange, Hexes, Entrance.Col, Entrance.Row);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("the entrance does not take the bed"), Arrange.IsHoldingFurnishing());
	HoverCell(Arrange, Hexes, 2, 1);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("the chest's hex does not take the bed"), Arrange.IsHoldingFurnishing());

	Arrange.UpdateArrangePointer(FVector::ZeroVector, FVector::ZeroVector, false);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("the bed is still held off the floor"), Arrange.IsHoldingFurnishing());

	HoverCell(Arrange, Hexes, 0, 0);
	Arrange.TurnArrangeFurniture(-3);
	Arrange.ConfirmArrangeFurniture();
	TestFalse(TEXT("the bed is down"), Arrange.IsHoldingFurnishing());
	TestEqual(TEXT("the bed's anchor is (0, 0)"), Arrange.PieceAt(1).X, 0);
	TestEqual(TEXT("the bed's row is 0"), Arrange.PieceAt(1).Y, 0);
	TestTrue(TEXT("the bed kept its facing"), FMath::IsNearlyEqual(Arrange.PieceAt(1).RotationDeg, 0.f, 0.01f));

	int32 LegalFacings = 0;
	int32 IllegalFacings = 0;
	for (int32 Step = 0; Step < 6; ++Step)
	{
		SolidStrongholdFurniture::FPlacedFurnishing Candidate = Starters[1];
		Candidate.X = 0;
		Candidate.Y = -2;
		Candidate.RotationDeg = static_cast<float>(Step) * FSolidFurnishings::FacingDeg;
		if (Arrange.CanPlace(Candidate))
		{
			++LegalFacings;
		}
		else
		{
			++IllegalFacings;
		}
	}
	TestTrue(TEXT("a bed can sit on the south edge"), LegalFacings > 0);
	TestTrue(TEXT("a bed facing off that edge is refused"), IllegalFacings > 0);

	FSolidFurnishings Restored;
	OpenCave(Restored);
	HoverCell(Restored, Hexes, 2, 0);
	Restored.ConfirmArrangeFurniture();
	Restored.TurnArrangeFurniture(2);
	HoverCell(Restored, Hexes, 1, -2);
	TestTrue(TEXT("esc puts the fireplace back"), Restored.PutBackArrangeFurniture());
	TestTrue(TEXT("esc leaves the mode on"), Restored.IsOn());
	TestFalse(TEXT("esc is no longer holding"), Restored.IsHoldingFurnishing());
	TestEqual(TEXT("the fireplace is back on (2, 0)"), Restored.PieceAt(0).X, 2);
	TestEqual(TEXT("the fireplace is back on row 0"), Restored.PieceAt(0).Y, 0);
	TestTrue(TEXT("the fireplace faces the way it started"), Restored.PieceAt(0).RotationDeg == 0.f);

	HoverCell(Restored, Hexes, 2, 0);
	Restored.ConfirmArrangeFurniture();
	Restored.TurnArrangeFurniture(2);
	HoverCell(Restored, Hexes, 1, -2);
	FSolidFurnishings::FContext Plate;
	Plate.bInStronghold = true;
	TestTrue(TEXT("the plate turns the mode off"), Restored.Toggle(Plate));
	TestFalse(TEXT("the mode is off"), Restored.IsOn());
	TestFalse(TEXT("leaving the mode is not holding"), Restored.IsHoldingFurnishing());
	TestEqual(TEXT("the fireplace was put back"), Restored.PieceAt(0).X, 2);
	TestTrue(TEXT("the facing was put back"), Restored.PieceAt(0).RotationDeg == 0.f);

	FSolidFurnishings Left;
	OpenCave(Left);
	HoverCell(Left, Hexes, 2, 1);
	Left.ConfirmArrangeFurniture();
	Left.TurnArrangeFurniture(1);
	Left.Leave();
	TestFalse(TEXT("leaving the stronghold ends the mode"), Left.IsOn());
	TestFalse(TEXT("the chest was not left held"), Left.IsHoldingFurnishing());
	TestEqual(TEXT("the chest is on (2, 1)"), Left.PieceAt(2).X, 2);
	TestEqual(TEXT("the chest is on row 1"), Left.PieceAt(2).Y, 1);
	TestTrue(TEXT("the chest faces the way it started"), Left.PieceAt(2).RotationDeg == 0.f);

	FSolidFurnishings Floor;
	OpenCave(Floor);
	const SolidStrongholdGrid::FHex* East = SolidStrongholdFurniture::FindCell(Hexes, 2, 0);
	TestNotNull(TEXT("hex (2, 0)"), East);
	if (East)
	{
		Floor.UpdateArrangePointer(
			FVector(East->Center.X, East->Center.Y, 400.f),
			FVector(0.f, 0.f, -1.f),
			true);
		TestEqual(
			TEXT("a ray onto the fireplace hex names the fireplace"),
			FString(Floor.ArrangeHoverName()),
			FString(TEXT("Fireplace")));
		Floor.UpdateArrangePointer(FVector(8000.f, 8000.f, 400.f), FVector(0.f, 0.f, -1.f), true);
		TestTrue(TEXT("a ray off the cave has no name"), FString(Floor.ArrangeHoverName()).IsEmpty());
		Floor.UpdateArrangePointer(
			FVector(East->Center.X, East->Center.Y, 400.f),
			FVector(0.f, 0.f, 1.f),
			true);
		TestTrue(TEXT("a ray away from the floor has no name"), FString(Floor.ArrangeHoverName()).IsEmpty());
	}

	const FIntPoint OriginCell = FIntPoint::ZeroValue;
	const TUniquePtr<FSolidStronghold> Owned = SolidStronghold::Make(
		ESolidStrongholdType::Tower,
		ESolidStrongholdSize::Average,
		OriginCell,
		FVector2D::ZeroVector);
	const SolidStronghold::FSolidTower* Tower = static_cast<const SolidStronghold::FSolidTower*>(Owned.Get());
	TestNotNull(TEXT("average tower"), Tower);
	if (!Tower)
	{
		return false;
	}
	ASolidTowerInterior* Interior = NewObject<ASolidTowerInterior>();
	TestNotNull(TEXT("tower interior"), Interior);
	if (!Interior)
	{
		return false;
	}
	Interior->SetTower(*Tower);
	TestEqual(TEXT("every tower floor can be named"), Interior->ArrangeFloorCount(), Tower->FloorCount());
	TestTrue(TEXT("the tower has an upper floor"), Tower->FloorCount() >= 2);
	float GroundZ = 0.f;
	float UpperZ = 0.f;
	TestTrue(TEXT("the ground floor has a height"), Interior->ArrangeFloorZ(0, GroundZ));
	TestTrue(TEXT("the next floor has a height"), Interior->ArrangeFloorZ(1, UpperZ));
	TestEqual(TEXT("feet on the ground use that floor"), Interior->ArrangeFloorUnderFeet(FVector(0.f, 0.f, GroundZ + 10.f)), 0);
	TestEqual(
		TEXT("feet on the next floor use that floor"),
		Interior->ArrangeFloorUnderFeet(FVector(0.f, 0.f, UpperZ + 10.f)),
		1);

	TArray<SolidStrongholdGrid::FHex> Ground;
	TestTrue(TEXT("the ground floor has hexes"), Interior->CollectArrangeFloor(0, Ground));
	int32 DoorX = 0;
	int32 DoorY = 0;
	const bool bDoorKept = Interior->ArrangeEntrance(0, DoorX, DoorY);
	bool bDoorInRoom = false;
	for (const SolidStrongholdGrid::FHex& Hex : Ground)
	{
		if (FVector2D::DistSquared(Hex.Center, Tower->DoorHexCenter()) < 1.f)
		{
			bDoorInRoom = true;
			if (bDoorKept)
			{
				TestEqual(TEXT("the entrance column is the door hex"), DoorX, Hex.Col);
				TestEqual(TEXT("the entrance row is the door hex"), DoorY, Hex.Row);
			}
		}
	}
	TestTrue(TEXT("a dropped door hex is not a furniture cell"), bDoorKept == bDoorInRoom);

	TArray<SolidStrongholdGrid::FHex> Upper;
	TestTrue(TEXT("the upper floor has its own hexes"), Interior->CollectArrangeFloor(1, Upper));
	TestTrue(TEXT("another floor is a different list"), Upper.Num() > 0);

	const int32 Table = 3;
	const SolidStrongholdFurniture::FItem* TableItem = SolidStrongholdFurniture::ItemAt(Table);
	TestNotNull(TEXT("small table is the fourth row"), TableItem);
	if (!TableItem)
	{
		return false;
	}
	TestEqual(TEXT("the fourth row is Small Table"), FString(TableItem->Name), FString(TEXT("Small Table")));

	FSolidFurnishings Column;
	OpenCave(Column);
	TestFalse(TEXT("a closed column ignores Up and Down"), Column.MoveFurnishingBrowser(1));
	HoverCell(Column, Hexes, 1, 0);
	Column.ConfirmArrangeFurniture();
	TestEqual(TEXT("the column starts on Fireplace"), Column.FurnishingBrowserHighlight(), 0);
	TestTrue(TEXT("Down leaves Fireplace"), Column.MoveFurnishingBrowser(1));
	TestEqual(TEXT("Down lands on Bed"), Column.FurnishingBrowserHighlight(), 1);
	TestTrue(TEXT("Up returns to Fireplace"), Column.MoveFurnishingBrowser(-1));
	TestEqual(TEXT("Up lands on Fireplace"), Column.FurnishingBrowserHighlight(), 0);
	TestTrue(TEXT("Up wraps to Small Table"), Column.MoveFurnishingBrowser(-1));
	TestEqual(TEXT("the highlight is Small Table"), Column.FurnishingBrowserHighlight(), 3);
	HoverCell(Column, Hexes, 1, -2);
	Column.ConfirmArrangeFurniture();
	TestEqual(TEXT("another empty hex keeps the highlight"), Column.FurnishingBrowserHighlight(), 3);
	TestTrue(TEXT("the pointer on an empty hex has no name"), FString(Column.ArrangeHoverName()).IsEmpty());
	HoverCell(Column, Hexes, 2, 0);
	TestEqual(TEXT("the pointer on the fireplace names the fireplace"), FString(Column.ArrangeHoverName()), FString(TEXT("Fireplace")));

	UWorld* ColumnWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SolidArrangeCatalogWorld"));
	UTEST_NOT_NULL(TEXT("catalogue world"), ColumnWorld);
	USolidGameInstance* Instance = NewObject<USolidGameInstance>();
	UTEST_NOT_NULL(TEXT("catalogue game instance"), Instance);
	ColumnWorld->SetGameInstance(Instance);
	USolidCompany* Company = Instance->GetCompany();
	UTEST_NOT_NULL(TEXT("catalogue company"), Company);
	FSolidStronghold* Stronghold = Company->GetStronghold();
	UTEST_NOT_NULL(TEXT("catalogue stronghold"), Stronghold);
	Stronghold->Furnishings = Starters;
	Column.AfterShow(ColumnWorld);

	HoverCell(Column, Hexes, 1, -2);
	TestFalse(TEXT("the fireplace is already at its limit"), Column.LiftFurnishingCatalog(0));
	TestEqual(TEXT("a refused row adds nothing"), Column.PieceCount(), 3);

	TestTrue(TEXT("a second chest lifts"), Column.LiftFurnishingCatalog(2));
	TestEqual(TEXT("the new chest has the grid"), Column.PieceAt(3).Slots.Num(), SolidStorage::Count);
	bool bEmptyChest = true;
	for (const FSolidItem& Slot : Column.PieceAt(3).Slots)
	{
		bEmptyChest = bEmptyChest && Slot.IsEmpty();
	}
	TestTrue(TEXT("the new chest starts empty"), bEmptyChest);
	TestTrue(TEXT("the new chest is discarded"), Column.PutBackArrangeFurniture());
	TestEqual(TEXT("the starters are unchanged"), Column.PieceCount(), 3);

	TArray<SolidStrongholdFurniture::FPlacedFurnishing> ThreeChests = Starters;
	SolidStrongholdFurniture::FPlacedFurnishing ExtraChest;
	ExtraChest.ItemIndex = 2;
	ThreeChests.Add(ExtraChest);
	ThreeChests.Add(ExtraChest);
	HoverCell(Column, Hexes, 1, -2);
	Stronghold->Furnishings = ThreeChests;
	TestFalse(TEXT("three chests stop a fourth"), Column.LiftFurnishingCatalog(2));
	Stronghold->Furnishings = Starters;

	TArray<SolidStrongholdFurniture::FPlacedFurnishing> TenTables = Starters;
	SolidStrongholdFurniture::FPlacedFurnishing ExtraTable;
	ExtraTable.ItemIndex = Table;
	for (int32 Added = 0; Added < 10; ++Added)
	{
		TenTables.Add(ExtraTable);
	}
	Stronghold->Furnishings = TenTables;
	TestFalse(TEXT("ten small tables stop an eleventh"), Column.LiftFurnishingCatalog(Table));
	Stronghold->Furnishings = Starters;

	TestTrue(TEXT("a small table lifts onto the hover hex"), Column.LiftFurnishingCatalog(Table));
	TestTrue(TEXT("the small table is held"), Column.IsHoldingFurnishing());
	TestEqual(TEXT("the new piece is the fourth"), Column.PieceCount(), 4);
	TestEqual(TEXT("the small table uses the hover column"), Column.PieceAt(3).X, 1);
	TestEqual(TEXT("the small table uses the hover row"), Column.PieceAt(3).Y, -2);
	TestTrue(TEXT("esc discards the small table"), Column.PutBackArrangeFurniture());
	TestEqual(TEXT("the discarded table is gone"), Column.PieceCount(), 3);
	TestFalse(TEXT("nothing is held after the discard"), Column.IsHoldingFurnishing());
	TestEqual(TEXT("a discarded table is not written"), Stronghold->Furnishings.Num(), 3);

	HoverCell(Column, Hexes, 1, 0);
	TestTrue(TEXT("the small table lifts again"), Column.LiftFurnishingCatalog(Table));
	HoverCell(Column, Hexes, 1, 0);
	Column.ConfirmArrangeFurniture();
	TestFalse(TEXT("the small table goes down on the empty hex"), Column.IsHoldingFurnishing());
	TestEqual(TEXT("the list gains the small table"), Stronghold->Furnishings.Num(), 4);
	TestEqual(TEXT("the added row is the small table"), Stronghold->Furnishings[3].ItemIndex, Table);
	TestEqual(TEXT("the added table is on column 1"), Stronghold->Furnishings[3].X, 1);
	TestEqual(TEXT("the added table is on row 0"), Stronghold->Furnishings[3].Y, 0);

	HoverCell(Column, Hexes, 1, -2);
	TestTrue(TEXT("the second bed lifts"), Column.LiftFurnishingCatalog(1));
	TestTrue(TEXT("the second bed is held"), Column.IsHoldingFurnishing());
	Column.PutBackArrangeFurniture();

	HoverCell(Column, Hexes, 1, 0);
	TestFalse(TEXT("the fireplace is still at its limit on the hover hex"), Column.LiftFurnishingCatalog(0));
	TestEqual(TEXT("a refused hover row adds nothing"), Column.PieceCount(), 4);
	TestTrue(TEXT("a small table lifts onto the hover hex"), Column.LiftFurnishingCatalog(Table));
	TestTrue(TEXT("the hover table is held"), Column.IsHoldingFurnishing());
	TestEqual(TEXT("the hover table is the fifth piece"), Column.PieceCount(), 5);
	TestEqual(TEXT("the hover table uses the pointer column"), Column.PieceAt(4).X, 1);
	TestEqual(TEXT("the hover table uses the pointer row"), Column.PieceAt(4).Y, 0);
	TestTrue(TEXT("esc discards the hover table"), Column.PutBackArrangeFurniture());
	TestEqual(TEXT("the discarded hover table is gone"), Column.PieceCount(), 4);

	ColumnWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidArrangeRememberTest,
	"SolidCore1.Stronghold.ArrangeRemember",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidArrangeRememberTest::RunTest(const FString& Parameters)
{
	TArray<SolidStrongholdFurniture::FPlacedFurnishing> List = SolidStrongholdFurniture::StartingFurnishings();
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing> Started = List;
	TestEqual(TEXT("a new game list is the starter three"), List.Num(), 3);
	if (List.Num() != 3)
	{
		return false;
	}

	TArray<SolidStrongholdGrid::FHex> Hexes;
	SolidDungeonLevel::CollectMeagreHexes(Hexes);
	const SolidStrongholdGrid::FCell Entrance = SolidDungeonLevel::MeagreEntranceCell();
	const SolidStrongholdGrid::FCell Captain = SolidDungeonLevel::MeagreCaptainCell();

	FSolidFurnishings Arrange;
	FSolidFurnishings::FContext Context;
	Context.bInStronghold = true;
	Arrange.Toggle(Context);
	Arrange.Open(List, Hexes, Entrance, true, Captain, true, 0.f);

	UWorld* RememberWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SolidArrangeRememberWorld"));
	UTEST_NOT_NULL(TEXT("remember world"), RememberWorld);
	USolidGameInstance* Instance = NewObject<USolidGameInstance>();
	UTEST_NOT_NULL(TEXT("remember game instance"), Instance);
	RememberWorld->SetGameInstance(Instance);
	USolidCompany* Company = Instance->GetCompany();
	UTEST_NOT_NULL(TEXT("remember company"), Company);
	FSolidStronghold* Stronghold = Company->GetStronghold();
	UTEST_NOT_NULL(TEXT("remember stronghold"), Stronghold);
	Stronghold->Furnishings = List;
	Arrange.AfterShow(RememberWorld);

	HoverCell(Arrange, Hexes, 2, 0);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("confirm lifts the fireplace"), Arrange.IsHoldingFurnishing());
	Arrange.TurnArrangeFurniture(1);
	HoverCell(Arrange, Hexes, 1, -2);
	TestTrue(TEXT("esc puts the fireplace back"), Arrange.PutBackArrangeFurniture());
	TestEqual(TEXT("the fireplace stays on (2, 0)"), Stronghold->Furnishings[0].X, Started[0].X);
	TestEqual(TEXT("the fireplace stays on row 0"), Stronghold->Furnishings[0].Y, Started[0].Y);
	TestTrue(TEXT("the fireplace facing stays"), Stronghold->Furnishings[0].RotationDeg == Started[0].RotationDeg);

	HoverCell(Arrange, Hexes, 0, -1);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("confirm lifts the bed"), Arrange.IsHoldingFurnishing());
	HoverCell(Arrange, Hexes, 0, 0);
	Arrange.TurnArrangeFurniture(1);
	float HeldYaw = Arrange.HeldFurnishingRotationDeg();
	SolidStrongholdFurniture::FPlacedFurnishing Candidate = Arrange.PieceAt(1);
	Candidate.X = 0;
	Candidate.Y = 0;
	Candidate.RotationDeg = HeldYaw;
	if (!Arrange.CanPlace(Candidate))
	{
		Arrange.TurnArrangeFurniture(-1);
		HeldYaw = Arrange.HeldFurnishingRotationDeg();
	}
	Arrange.ConfirmArrangeFurniture();
	TestFalse(TEXT("a legal confirm puts the bed down"), Arrange.IsHoldingFurnishing());
	TestEqual(TEXT("the bed anchor is remembered"), Stronghold->Furnishings[1].X, 0);
	TestEqual(TEXT("the bed row is remembered"), Stronghold->Furnishings[1].Y, 0);
	TestTrue(
		TEXT("the bed facing is remembered"),
		FMath::IsNearlyEqual(Stronghold->Furnishings[1].RotationDeg, HeldYaw, 0.01f));
	TestEqual(TEXT("the fireplace column stays"), Stronghold->Furnishings[0].X, Started[0].X);
	TestEqual(TEXT("the fireplace row stays"), Stronghold->Furnishings[0].Y, Started[0].Y);
	TestEqual(TEXT("the chest column stays"), Stronghold->Furnishings[2].X, Started[2].X);
	TestEqual(TEXT("the chest row stays"), Stronghold->Furnishings[2].Y, Started[2].Y);
	TestTrue(TEXT("the chest facing stays"), Stronghold->Furnishings[2].RotationDeg == Started[2].RotationDeg);

	HoverCell(Arrange, Hexes, 2, 1);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("confirm lifts the chest"), Arrange.IsHoldingFurnishing());
	HoverCell(Arrange, Hexes, Entrance.Col, Entrance.Row);
	Arrange.ConfirmArrangeFurniture();
	TestTrue(TEXT("the entrance does not take the chest"), Arrange.IsHoldingFurnishing());
	TestEqual(TEXT("the chest column is unchanged"), Stronghold->Furnishings[2].X, Started[2].X);
	TestEqual(TEXT("the chest row is unchanged"), Stronghold->Furnishings[2].Y, Started[2].Y);

	Arrange.Leave();
	TestEqual(TEXT("the chest is still on (2, 1)"), Stronghold->Furnishings[2].X, 2);
	TestEqual(TEXT("the chest is still on row 1"), Stronghold->Furnishings[2].Y, 1);

	RememberWorld->DestroyWorld(false);
	return true;
}

#endif
