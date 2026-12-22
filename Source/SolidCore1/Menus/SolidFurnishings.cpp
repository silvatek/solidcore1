#include "SolidFurnishings.h"

#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HUD/SolidPointer.h"
#include "Player/SolidClickMove.h"
#include "Components/CapsuleComponent.h"
#include "Company/SolidCompany.h"
#include "SolidCharacter.h"
#include "SolidCore1.h"
#include "SolidGameMode.h"
#include "Strongholds/SolidStronghold.h"
#include "UI/SolidUiLook.h"
#include "UI/SolidUiManager.h"
#include "Strongholds/Actors/SolidStrongholdInterior.h"
#include "Strongholds/Furnishings/Actors/SolidFurnishing.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "Strongholds/Furnishings/SolidStrongholdGrid.h"
#include "Styling/CoreStyle.h"
#include "UI/SolidUiTheme.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

bool FSolidFurnishings::IsOverlay() const
{
	return false;
}

void FSolidFurnishings::AfterShow(UWorld* LiveWorld)
{
	ShownWorld = LiveWorld;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	if (!Arrange.IsOn())
	{
		FSolidArrange::FContext Context;
		Context.bInStronghold = GameMode->IsInStronghold();
		Context.bOverlay = GameMode->GetUiManager().IsOverlaid();
		if (Arrange.Toggle(Context))
		{
			if (Arrange.IsOn())
			{
				BindArrangeFloor(GameMode);
				RefreshArrangeSign();
			}
			ApplyArrangeBody(LiveWorld);
		}
	}
	if (!Arrange.IsOn())
	{
		Close();
	}
}

void FSolidFurnishings::Close()
{
	FSolidUiPanel::Close();
	UWorld* LiveWorld = ShownWorld.Get();
	ShownWorld.Reset();
	if (!Arrange.IsOn())
	{
		return;
	}
	Arrange.Leave();
	SetHeldOffFloor(false);
	ApplyArrangeActors();
	if (ASolidStrongholdInterior* Interior = ArrangeRoom.Get())
	{
		Interior->HideArrangeHighlight();
		Interior->SetFloorGridVisible(false);
	}
	RefreshArrangeSign();
	ClearArrangeFloor();
	ApplyArrangeBody(LiveWorld);
}

bool FSolidFurnishings::Refresh(UWorld* LiveWorld)
{
	if (!LiveWorld || !IsOpen())
	{
		return false;
	}
	SetIndex(FurnishingBrowserHighlight());
	const TCHAR* HeldName = HeldFurnishingName();
	ShowSelectedItem(HeldName && HeldName[0] != 0 ? FString(HeldName) : FString(TEXT("Nothing selected")));
	return false;
}

const TCHAR* FSolidFurnishings::HeldFurnishingName() const
{
	if (!Arrange.IsHolding())
	{
		return TEXT("");
	}
	const SolidStrongholdFurniture::FItem* Item =
		SolidStrongholdFurniture::ItemAt(Arrange.PieceAt(Arrange.HeldIndex()).ItemIndex);
	return Item ? Item->Name : TEXT("");
}

void FSolidFurnishings::BindArrangeRoom(ASolidStrongholdInterior* Interior)
{
	ArrangeActors.Reset();
	bArrangeOffFloor = false;
	ArrangeRoom = Interior;
}

void FSolidFurnishings::AddArrangeActor(ASolidFurnishing* Piece)
{
	if (Piece)
	{
		ArrangeActors.Add(Piece);
	}
}

void FSolidFurnishings::BindArrangeFloor(ASolidGameMode* GameMode)
{
	ASolidStrongholdInterior* Interior = GameMode ? GameMode->GetStrongholdInterior() : nullptr;
	BindArrangeRoom(Interior);
	if (Interior)
	{
		Interior->SetFloorGridVisible(true);
	}
	UWorld* World = ShownWorld.Get();
	ASolidCharacter* Captain = nullptr;
	if (World)
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			Captain = Cast<ASolidCharacter>(PC->GetPawn());
		}
	}
	if (!Interior || !Captain || !World)
	{
		Arrange.Open(
			TArray<SolidStrongholdFurniture::FPlacedFurnishing>(),
			TArray<SolidStrongholdGrid::FHex>(),
			SolidStrongholdGrid::FCell(),
			false,
			SolidStrongholdGrid::FCell(),
			false,
			0.f);
		return;
	}

	const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.f;
	const FVector Feet = Captain->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const int32 Floor = Interior->ArrangeFloorUnderFeet(Feet);
	TArray<SolidStrongholdGrid::FHex> Cells;
	float FloorZ = 0.f;
	if (Floor == INDEX_NONE || !Interior->CollectArrangeFloor(Floor, Cells) || !Interior->ArrangeFloorZ(Floor, FloorZ))
	{
		Arrange.Open(
			TArray<SolidStrongholdFurniture::FPlacedFurnishing>(),
			TArray<SolidStrongholdGrid::FHex>(),
			SolidStrongholdGrid::FCell(),
			false,
			SolidStrongholdGrid::FCell(),
			false,
			0.f);
		return;
	}

	int32 EntranceX = 0;
	int32 EntranceY = 0;
	const bool bEntrance = Interior->ArrangeEntrance(Floor, EntranceX, EntranceY);
	const SolidStrongholdGrid::FCell Entrance{ EntranceX, EntranceY };

	bool bCaptainCell = false;
	SolidStrongholdGrid::FCell CaptainCell;
	const FVector LocalFeet = Interior->GetActorTransform().InverseTransformPosition(Feet);
	const FVector HexFeet = Interior->RoomPointOnHexGrid(LocalFeet);
	const FVector2D Plan(HexFeet.X, HexFeet.Y);
	for (const SolidStrongholdGrid::FHex& Hex : Cells)
	{
		if (SolidStrongholdGrid::PointInHex(Plan, Hex.Center, Hex.YawDeg, Hex.bReflect))
		{
			bCaptainCell = true;
			CaptainCell.Col = Hex.Col;
			CaptainCell.Row = Hex.Row;
			break;
		}
	}

	TArray<SolidStrongholdFurniture::FPlacedFurnishing> Pieces;
	for (TActorIterator<ASolidFurnishing> It(World); It; ++It)
	{
		ASolidFurnishing* Piece = *It;
		if (!Piece || Piece->GetOwner() != Interior || Piece->IsActorBeingDestroyed() || !Piece->HasPlacement())
		{
			continue;
		}
		if (Piece->GetPlacement().Level != Floor)
		{
			continue;
		}
		Pieces.Add(Piece->GetPlacement());
		AddArrangeActor(Piece);
	}
	Arrange.Open(Pieces, Cells, Entrance, bEntrance, CaptainCell, bCaptainCell, FloorZ, Floor);
	ApplyArrangeActors();
}

void FSolidFurnishings::ClearArrangeFloor()
{
	bArrangeOffFloor = false;
	ArrangeActors.Reset();
	ArrangeRoom.Reset();
}

void FSolidFurnishings::RefreshArrangeSign()
{
	if (ASolidStrongholdInterior* Interior = ArrangeRoom.Get())
	{
		Interior->SetArrangeSignDone(Arrange.IsOn());
	}
}

bool FSolidFurnishings::LiftFurnishingCatalog(const int32 Row)
{
	if (!Arrange.IsOn())
	{
		return false;
	}
	UWorld* LiveWorld = ShownWorld.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing> None;
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted = Stronghold ? Stronghold->Furnishings : None;
	if (Arrange.LiftCatalog(Row, Counted) != FSolidArrange::EConfirm::Lifted)
	{
		return false;
	}
	ApplyArrangeActors();
	return true;
}

bool FSolidFurnishings::MoveFurnishingBrowser(const int32 Steps)
{
	if (!Arrange.IsOn())
	{
		return false;
	}
	return Arrange.MoveCatalog(Steps, GetRowCount());
}

void FSolidFurnishings::TurnArrangeFurniture(const int32 Steps)
{
	if (!Arrange.IsOn() || !Arrange.IsHolding() || Steps == 0)
	{
		return;
	}
	Arrange.Turn(Steps);
	ApplyArrangeActors();
}

bool FSolidFurnishings::PutBackArrangeFurniture()
{
	if (!Arrange.PutBack())
	{
		return false;
	}
	SetHeldOffFloor(false);
	ApplyArrangeActors();
	return true;
}

void FSolidFurnishings::UpdateArrangePointer(
	const FVector& Origin,
	const FVector& Direction,
	const bool bPointer)
{
	if (!Arrange.IsOn())
	{
		return;
	}
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	if (!bPointer || !Interior)
	{
		SetHeldOffFloor(false);
		Arrange.ClearHover();
		ApplyArrangeActors();
		return;
	}

	const FVector LocalOrigin = Interior->GetActorTransform().InverseTransformPosition(Origin);
	const FVector LocalDirection = Interior->GetActorTransform().InverseTransformVector(Direction);
	FSolidArrange::FTrace Hit;
	constexpr float MaxRayCm = 80000.f;
	const bool bFloor = Arrange.Trace(
		Interior->RoomPointOnHexGrid(LocalOrigin),
		Interior->RoomDirectionOnHexGrid(LocalDirection),
		MaxRayCm,
		Hit);
	float FloorDistance = 0.f;
	if (bFloor)
	{
		const FVector WorldFloor = Interior->GetActorTransform().TransformPosition(Interior->HexPointInRoom(Hit.Point));
		FloorDistance = FVector::Dist(Origin, WorldFloor);
	}
	int32 PieceX = 0;
	int32 PieceY = 0;
	if (FurnishingInFront(Origin, Direction, FloorDistance, bFloor, PieceX, PieceY))
	{
		SetHeldOffFloor(false);
		Arrange.SetHover(PieceX, PieceY);
	}
	else if (!bFloor)
	{
		SetHeldOffFloor(false);
		Arrange.ClearHover();
	}
	else if (Hit.bCell)
	{
		SetHeldOffFloor(false);
		Arrange.SetHover(Hit.X, Hit.Y);
	}
	else
	{
		Arrange.ClearHover();
		SetHeldOffFloor(Arrange.IsHolding(), Hit.Point);
	}
	ApplyArrangeActors();
}

void FSolidFurnishings::ConfirmArrangeFurniture()
{
	if (!Arrange.IsOn())
	{
		return;
	}
	const FSolidArrange::EConfirm Result = Arrange.Confirm();
	if (Result == FSolidArrange::EConfirm::Placed)
	{
		UWorld* LiveWorld = ShownWorld.Get();
		ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
		USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
		FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
		if (!Stronghold || !Arrange.WritePlaced(Stronghold->Furnishings))
		{
			UE_LOG(LogSolid, Warning, TEXT("Arrange put a piece down that is not on the stronghold list."));
		}
	}
	ApplyArrangeActors();
}

void FSolidFurnishings::ApplyArrangeBody(UWorld* LiveWorld)
{
	ASolidCharacter* Captain = nullptr;
	if (LiveWorld)
	{
		if (APlayerController* PC = LiveWorld->GetFirstPlayerController())
		{
			Captain = Cast<ASolidCharacter>(PC->GetPawn());
		}
	}
	if (Captain)
	{
		Captain->SetArrangeHidden(Arrange.IsOn());
	}
}

void FSolidFurnishings::SetHeldOffFloor(const bool bOffFloor, const FVector& Local)
{
	bArrangeOffFloor = bOffFloor;
	if (bOffFloor)
	{
		ArrangeOffFloorLocal = Local;
	}
}

void FSolidFurnishings::ApplyArrangeActors()
{
	SpawnHeldFurnishing();
	DiscardSpareArrangeActors();

	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	if (!Interior)
	{
		return;
	}
	const int32 Held = Arrange.HeldIndex();
	for (int32 Index = 0; Index < ArrangeActors.Num(); ++Index)
	{
		ASolidFurnishing* Piece = ArrangeActors[Index].Get();
		if (!Piece)
		{
			continue;
		}
		FSolidArrange::FDraw Draw;
		if (!Arrange.DrawOf(Index, Draw))
		{
			continue;
		}
		const bool bHeld = Index == Held;
		Piece->SetGhost(bHeld);
		if (bHeld && bArrangeOffFloor)
		{
			Interior->MoveFurnishingTo(Piece, ArrangeOffFloorLocal, Draw.Yaw);
		}
		else
		{
			Interior->MoveFurnishingTo(Piece, Draw.Local, Draw.Yaw);
		}
		if (!bHeld)
		{
			Piece->SetPlacement(Arrange.PieceAt(Index));
		}
	}

	TArray<SolidStrongholdGrid::FHex> Highlight;
	Arrange.HighlightHexes(Highlight);
	if (Highlight.Num() == 0)
	{
		Interior->HideArrangeHighlight();
	}
	else
	{
		Interior->ShowArrangeHighlight(Highlight, Arrange.FloorZ());
	}
}

void FSolidFurnishings::SpawnHeldFurnishing()
{
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	UWorld* World = Interior ? Interior->GetWorld() : nullptr;
	const int32 Held = Arrange.HeldIndex();
	if (!Interior || !World || Held == INDEX_NONE || ArrangeActors.Num() > Held)
	{
		return;
	}
	if (ArrangeActors.Num() != Held)
	{
		return;
	}
	const SolidStrongholdFurniture::FPlacedFurnishing& Used = Arrange.PieceAt(Held);
	const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Used.ItemIndex);
	if (!Item || !Item->ActorClass)
	{
		return;
	}
	FSolidArrange::FDraw Draw;
	const bool bDrawn = Arrange.DrawOf(Held, Draw);
	const FVector Local = bDrawn ? Draw.Local : FVector::ZeroVector;
	const float Yaw = bDrawn ? Draw.Yaw : Used.RotationDeg;
	const FTransform ActorXf = Interior->GetActorTransform();
	const FVector WorldPos = ActorXf.TransformPosition(Interior->HexPointInRoom(Local));
	const FRotator WorldRot = ActorXf.TransformRotation(
		FRotator(0.f, Interior->HexFacingInRoom(Yaw), 0.f).Quaternion()).Rotator();
	const FTransform SpawnXf(WorldRot, WorldPos);
	ASolidFurnishing* Piece = World->SpawnActorDeferred<ASolidFurnishing>(
		Item->ActorClass,
		SpawnXf,
		Interior,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Piece)
	{
		return;
	}
	Piece->FinishSpawning(SpawnXf);
	Piece->AttachToActor(Interior, FAttachmentTransformRules::KeepWorldTransform);
	ArrangeActors.Add(Piece);
}

void FSolidFurnishings::DiscardSpareArrangeActors()
{
	while (ArrangeActors.Num() > Arrange.PieceCount())
	{
		if (ASolidFurnishing* Piece = ArrangeActors.Last().Get())
		{
			Piece->Destroy();
		}
		ArrangeActors.Pop(EAllowShrinking::No);
	}
}

bool FSolidFurnishings::FurnishingInFront(
	const FVector& Origin,
	const FVector& Direction,
	const float FloorDistance,
	const bool bHasFloor,
	int32& OutX,
	int32& OutY) const
{
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	UWorld* World = Interior ? Interior->GetWorld() : nullptr;
	if (!World || !Interior || Direction.IsNearlyZero())
	{
		return false;
	}

	const FVector Dir = Direction.GetSafeNormal();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ArrangePointer), false);
	const int32 Held = Arrange.HeldIndex();
	if (ArrangeActors.IsValidIndex(Held))
	{
		if (AActor* Ghost = ArrangeActors[Held].Get())
		{
			Params.AddIgnoredActor(Ghost);
		}
	}

	FHitResult Hit;
	constexpr float MaxRayCm = 80000.f;
	if (!World->LineTraceSingleByChannel(
		Hit,
		Origin,
		Origin + Dir * MaxRayCm,
		ECC_Visibility,
		Params))
	{
		return false;
	}

	const ASolidFurnishing* Piece = Cast<ASolidFurnishing>(Hit.GetActor());
	if (!Piece || Piece->GetOwner() != Interior || !Piece->HasPlacement())
	{
		return false;
	}
	if (!FSolidArrange::FurnishingIsInFront(Hit.Distance, bHasFloor, FloorDistance))
	{
		return false;
	}

	OutX = Piece->GetPlacement().X;
	OutY = Piece->GetPlacement().Y;
	return true;
}

void FSolidFurnishings::ShowSelectedItem(const FString& Label)
{
	SelectedItemText = Label;
	if (SelectedItemLine.IsValid())
	{
		SelectedItemLine->SetText(FText::FromString(SelectedItemText));
	}
}

bool FSolidFurnishings::IsLaunchClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return false;
	}
	for (TActorIterator<ASolidStrongholdInterior> Interior(LiveWorld); Interior; ++Interior)
	{
		const int32 Count = Interior->ArrangeSignCount();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const UStaticMeshComponent* Plate = Interior->GetArrangeSignPlate(Index);
			if (!Plate)
			{
				continue;
			}
			const FBox Box = Plate->CalcBounds(Plate->GetComponentTransform()).GetBox();
			if (SolidPointer::RayHitsBox(Mouse.Origin, Mouse.Direction, Box, SolidClickMove::MaxRayCm))
			{
				if (IsOpen())
				{
					GameMode->GetUiManager().Hide();
					return false;
				}
				return true;
			}
		}
	}
	return false;
}

bool FSolidFurnishings::HandleArrangeClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !IsOpen())
	{
		return false;
	}
	UpdateArrangePointer(Mouse.Origin, Mouse.Direction, true);
	if (Mouse.bHasMouse && IsOpen() && CloseContains(Mouse.Absolute.X, Mouse.Absolute.Y))
	{
		RequestClose();
		return true;
	}
	int32 Row = INDEX_NONE;
	if (Mouse.bHasMouse && IsOpen() && SelectAt(Mouse.Absolute.X, Mouse.Absolute.Y))
	{
		Row = GetIndex();
	}
	if (Row != INDEX_NONE)
	{
		LiftFurnishingCatalog(Row);
	}
	else
	{
		ConfirmArrangeFurniture();
	}
	Refresh(LiveWorld);
	return true;
}

void FSolidFurnishings::BuildWidget()
{
	BuildList();
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TSharedRef<SButton> Close = SolidUiLook::SelectedButton(
		CloseLabel,
		FOnClicked::CreateLambda([this]()
		{
			RequestClose();
			return FReply::Handled();
		}));
	CloseButton = Close;
	SelectedItemLine = SolidUiLook::Line(SelectedItemText, Palette.Ink, SolidUiLook::Font());
	TSharedRef<SVerticalBox> SelectedItem = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 4.f))
		[
			SolidUiLook::Line(TEXT("Selected item"), Palette.Title, SolidUiLook::TitleFont())
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SelectedItemLine.ToSharedRef()
		];
	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(White)
			.BorderBackgroundColor(Palette.Bronze)
			.Padding(FMargin(4.f))
			[
				SNew(SBorder)
				.Visibility(EVisibility::HitTestInvisible)
				.BorderImage(White)
				.BorderBackgroundColor(Palette.Fill)
				.Padding(FMargin(8.f))
				[
					SelectedItem
				]
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			Rows.ToSharedRef()
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(FMargin(0.f, 12.f, 0.f, 0.f))
		[
			SNew(SBox)
			.MinDesiredWidth(96.f)
			.HeightOverride(36.f)
			[
				Close
			]
		];
	Widget = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Center)
		.Padding(FMargin(28.f))
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(White)
			.BorderBackgroundColor(Palette.Bronze)
			.Padding(FMargin(8.f))
			[
				SNew(SBorder)
				.Visibility(EVisibility::HitTestInvisible)
				.BorderImage(White)
				.BorderBackgroundColor(Palette.Fill)
				.Padding(FMargin(8.f))
				[
					Body
				]
			]
		];
}

int32 FSolidFurnishings::GetRowCount() const
{
	return SolidStrongholdFurniture::FurnitureCatalogue().Num();
}

FString FSolidFurnishings::GetRowLabel(const int32 Row) const
{
	const TArray<SolidStrongholdFurniture::FItem>& Catalog = SolidStrongholdFurniture::FurnitureCatalogue();
	if (!Catalog.IsValidIndex(Row))
	{
		return FString();
	}
	return Catalog[Row].Name;
}
