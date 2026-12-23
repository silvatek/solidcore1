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
#include "Game/SolidGameInstance.h"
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
	if (!IsOn())
	{
		FSolidFurnishings::FContext Context;
		Context.bInStronghold = GameMode->IsInStronghold();
		Context.bOverlay = GameMode->GetUiManager().IsOverlaid();
		if (Toggle(Context))
		{
			if (IsOn())
			{
				BindArrangeFloor(GameMode);
				RefreshArrangeSign();
			}
			ApplyArrangeBody(LiveWorld);
		}
	}
	if (!IsOn())
	{
		Close();
	}
}

void FSolidFurnishings::Close()
{
	FSolidUiPanel::Close();
	UWorld* LiveWorld = ShownWorld.Get();
	ShownWorld.Reset();
	if (!IsOn())
	{
		return;
	}
	Leave();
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
	if (GetIndex() != FurnishingBrowserHighlight())
	{
		SetIndex(FurnishingBrowserHighlight());
	}
	const TCHAR* HeldName = HeldFurnishingName();
	ShowSelectedItem(HeldName && HeldName[0] != 0 ? FString(HeldName) : FString(TEXT("Nothing selected")));
	return false;
}

const TCHAR* FSolidFurnishings::HeldFurnishingName() const
{
	if (!IsHoldingFurnishing())
	{
		return TEXT("");
	}
	const SolidStrongholdFurniture::FItem* Item =
		SolidStrongholdFurniture::ItemAt(PieceAt(HeldIndex()).ItemIndex);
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
	ASolidCharacter* CaptainPawn = nullptr;
	if (World)
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			CaptainPawn = Cast<ASolidCharacter>(PC->GetPawn());
		}
	}
	if (!Interior || !CaptainPawn || !World)
	{
		Open(
			TArray<SolidStrongholdFurniture::FPlacedFurnishing>(),
			TArray<SolidStrongholdGrid::FHex>(),
			SolidStrongholdGrid::FCell(),
			false,
			SolidStrongholdGrid::FCell(),
			false,
			0.f);
		return;
	}

	const UCapsuleComponent* Capsule = CaptainPawn->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.f;
	const FVector Feet = CaptainPawn->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const int32 Floor = Interior->ArrangeFloorUnderFeet(Feet);
	TArray<SolidStrongholdGrid::FHex> FloorCells;
	float FloorZ = 0.f;
	if (Floor == INDEX_NONE || !Interior->CollectArrangeFloor(Floor, FloorCells) || !Interior->ArrangeFloorZ(Floor, FloorZ))
	{
		Open(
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
	const SolidStrongholdGrid::FCell EntranceCell{ EntranceX, EntranceY };

	bool bCaptainCell = false;
	SolidStrongholdGrid::FCell CaptainCell;
	const FVector LocalFeet = Interior->GetActorTransform().InverseTransformPosition(Feet);
	const FVector HexFeet = Interior->RoomPointOnHexGrid(LocalFeet);
	const FVector2D Plan(HexFeet.X, HexFeet.Y);
	for (const SolidStrongholdGrid::FHex& Hex : FloorCells)
	{
		if (SolidStrongholdGrid::PointInHex(Plan, Hex.Center, Hex.YawDeg, Hex.bReflect))
		{
			bCaptainCell = true;
			CaptainCell.Col = Hex.Col;
			CaptainCell.Row = Hex.Row;
			break;
		}
	}

	TArray<SolidStrongholdFurniture::FPlacedFurnishing> FloorPieces;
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
		FloorPieces.Add(Piece->GetPlacement());
		AddArrangeActor(Piece);
	}
	Open(FloorPieces, FloorCells, EntranceCell, bEntrance, CaptainCell, bCaptainCell, FloorZ, Floor);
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
		Interior->SetArrangeSignDone(IsOn());
	}
}

bool FSolidFurnishings::LiftFurnishingCatalog(const int32 Row)
{
	if (!IsOn() || IsHoldingFurnishing())
	{
		return false;
	}
	UWorld* LiveWorld = ShownWorld.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	if (!Company && LiveWorld)
	{
		if (USolidGameInstance* Instance = LiveWorld->GetGameInstance<USolidGameInstance>())
		{
			Company = Instance->GetCompany();
		}
	}
	FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted = Stronghold ? Stronghold->Furnishings : Pieces;
	const FSolidFurnishings::EConfirm Lifted = bHover
		? LiftCatalogOnHover(Row, Counted)
		: TakeCatalogRow(Row, Counted, HoverX, HoverY);
	if (Lifted != FSolidFurnishings::EConfirm::Lifted)
	{
		return false;
	}
	ApplyArrangeActors();
	return true;
}

bool FSolidFurnishings::MoveFurnishingBrowser(const int32 Steps)
{
	if (!IsOn())
	{
		return false;
	}
	return MoveCatalog(Steps, GetRowCount());
}

void FSolidFurnishings::TurnArrangeFurniture(const int32 Steps)
{
	if (!IsOn() || !IsHoldingFurnishing() || Steps == 0)
	{
		return;
	}
	Turn(Steps);
	ApplyArrangeActors();
}

int32 FSolidFurnishings::WheelSteps(const float Axis)
{
	const float Clamped = FMath::Clamp(Axis, -3.f, 3.f);
	return FMath::Clamp(FMath::RoundToInt(Clamped), -3, 3);
}

bool FSolidFurnishings::PutBackArrangeFurniture()
{
	if (!PutBack())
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
	if (!IsOn())
	{
		return;
	}
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	if (!bPointer)
	{
		SetHeldOffFloor(false);
		ClearHover();
		ApplyArrangeActors();
		return;
	}

	FVector TraceOrigin = Origin;
	FVector TraceDirection = Direction;
	if (Interior)
	{
		const FVector LocalOrigin = Interior->GetActorTransform().InverseTransformPosition(Origin);
		const FVector LocalDirection = Interior->GetActorTransform().InverseTransformVector(Direction);
		TraceOrigin = Interior->RoomPointOnHexGrid(LocalOrigin);
		TraceDirection = Interior->RoomDirectionOnHexGrid(LocalDirection);
	}
	FSolidFurnishings::FTrace Hit;
	constexpr float MaxRayCm = 80000.f;
	const bool bFloor = Trace(TraceOrigin, TraceDirection, MaxRayCm, Hit);
	float FloorDistance = 0.f;
	if (bFloor && Interior)
	{
		const FVector WorldFloor = Interior->GetActorTransform().TransformPosition(Interior->HexPointInRoom(Hit.Point));
		FloorDistance = FVector::Dist(Origin, WorldFloor);
	}
	int32 PieceX = 0;
	int32 PieceY = 0;
	if (Interior && FurnishingInFront(Origin, Direction, FloorDistance, bFloor, PieceX, PieceY))
	{
		SetHeldOffFloor(false);
		SetHover(PieceX, PieceY);
	}
	else if (!bFloor)
	{
		SetHeldOffFloor(false);
		ClearHover();
	}
	else if (Hit.bCell)
	{
		SetHeldOffFloor(false);
		SetHover(Hit.X, Hit.Y);
	}
	else
	{
		ClearHover();
		SetHeldOffFloor(IsHoldingFurnishing(), Hit.Point);
	}
	ApplyArrangeActors();
}

void FSolidFurnishings::ConfirmArrangeFurniture()
{
	if (!IsOn())
	{
		return;
	}
	const FSolidFurnishings::EConfirm Result = Confirm();
	if (Result == FSolidFurnishings::EConfirm::Placed)
	{
		if (UWorld* LiveWorld = ShownWorld.Get())
		{
			ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>();
			USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
			if (!Company)
			{
				if (USolidGameInstance* Instance = LiveWorld->GetGameInstance<USolidGameInstance>())
				{
					Company = Instance->GetCompany();
				}
			}
			FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
			if (!Stronghold || !WritePlaced(Stronghold->Furnishings))
			{
				UE_LOG(LogSolid, Warning, TEXT("Arrange put a piece down that is not on the stronghold list."));
			}
		}
	}
	ApplyArrangeActors();
}

void FSolidFurnishings::ApplyArrangeBody(UWorld* LiveWorld)
{
	ASolidCharacter* CaptainPawn = nullptr;
	if (LiveWorld)
	{
		if (APlayerController* PC = LiveWorld->GetFirstPlayerController())
		{
			CaptainPawn = Cast<ASolidCharacter>(PC->GetPawn());
		}
	}
	if (CaptainPawn)
	{
		CaptainPawn->SetArrangeHidden(IsOn());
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
	const int32 HeldAt = HeldIndex();
	for (int32 Index = 0; Index < ArrangeActors.Num(); ++Index)
	{
		ASolidFurnishing* Piece = ArrangeActors[Index].Get();
		if (!Piece)
		{
			continue;
		}
		FSolidFurnishings::FDraw Draw;
		if (!DrawOf(Index, Draw))
		{
			continue;
		}
		const bool bHeld = Index == HeldAt;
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
			Piece->SetPlacement(PieceAt(Index));
		}
	}

	TArray<SolidStrongholdGrid::FHex> HoverHexes;
	HighlightHexes(HoverHexes);
	if (HoverHexes.Num() == 0)
	{
		Interior->HideArrangeHighlight();
	}
	else
	{
		Interior->ShowArrangeHighlight(HoverHexes, FloorZ());
	}
}

void FSolidFurnishings::SpawnHeldFurnishing()
{
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	UWorld* World = Interior ? Interior->GetWorld() : nullptr;
	const int32 HeldAt = HeldIndex();
	if (!Interior || !World || HeldAt == INDEX_NONE || ArrangeActors.Num() > HeldAt)
	{
		return;
	}
	if (ArrangeActors.Num() != HeldAt)
	{
		return;
	}
	const SolidStrongholdFurniture::FPlacedFurnishing& Used = PieceAt(HeldAt);
	const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Used.ItemIndex);
	if (!Item || !Item->ActorClass)
	{
		return;
	}
	FSolidFurnishings::FDraw Draw;
	const bool bDrawn = DrawOf(HeldAt, Draw);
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
	while (ArrangeActors.Num() > PieceCount())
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
	const int32 HeldAt = HeldIndex();
	if (ArrangeActors.IsValidIndex(HeldAt))
	{
		if (AActor* Ghost = ArrangeActors[HeldAt].Get())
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
	if (!FSolidFurnishings::FurnishingIsInFront(Hit.Distance, bHasFloor, FloorDistance))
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

bool FSolidFurnishings::HandleWorldClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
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
	else if (!IsHoldingFurnishing())
	{
		ConfirmArrangeFurniture();
	}
	Refresh(LiveWorld);
	return true;
}

bool FSolidFurnishings::DropHeldFurnishing(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	if (!IsOpen() || !IsHoldingFurnishing())
	{
		return false;
	}
	UpdateArrangePointer(Mouse.Origin, Mouse.Direction, true);
	if (Mouse.bHasMouse && SelectAt(Mouse.Absolute.X, Mouse.Absolute.Y))
	{
		Refresh(LiveWorld);
		return false;
	}
	ConfirmArrangeFurniture();
	Refresh(LiveWorld);
	return !IsHoldingFurnishing();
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

namespace
{
	const SolidStrongholdFurniture::FPlacedFurnishing& EmptyPiece()
	{
		static const SolidStrongholdFurniture::FPlacedFurnishing Empty;
		return Empty;
	}
}

bool FSolidFurnishings::Toggle(const FContext& Context)
{
	if (Context.bOverlay || !Context.bInStronghold)
	{
		return false;
	}
	if (bOn)
	{
		PutBack();
		bOn = false;
		ClearHover();
		return true;
	}
	bOn = true;
	return true;
}

void FSolidFurnishings::Leave()
{
	PutBack();
	bOn = false;
	ClearHover();
}

void FSolidFurnishings::Open(
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& InPieces,
	const TArray<SolidStrongholdGrid::FHex>& InCells,
	const SolidStrongholdGrid::FCell& InEntrance,
	const bool bInHasEntrance,
	const SolidStrongholdGrid::FCell& InCaptain,
	const bool bInHasCaptain,
	const float InFloorZ,
	const int32 InLevel)
{
	PutBack();
	LastPlaced = INDEX_NONE;
	Pieces = InPieces;
	Cells = InCells;
	Entrance = InEntrance;
	bHasEntrance = bInHasEntrance;
	Captain = InCaptain;
	bHasCaptain = bInHasCaptain;
	FloorHeight = InFloorZ;
	FloorLevel = InLevel;
	bNewPiece = false;
	Held = INDEX_NONE;
	ClearHover();
}

void FSolidFurnishings::ClearHover()
{
	bHover = false;
}

void FSolidFurnishings::SetHover(const int32 X, const int32 Y)
{
	if (!bOn || !SolidStrongholdFurniture::FindCell(Cells, X, Y))
	{
		ClearHover();
		return;
	}
	bHover = true;
	HoverX = X;
	HoverY = Y;
	if (Held != INDEX_NONE)
	{
		GhostUsed.X = X;
		GhostUsed.Y = Y;
	}
}

const TCHAR* FSolidFurnishings::ArrangeHoverName() const
{
	if (!bOn || !bHover)
	{
		return TEXT("");
	}
	const int32 Placed = PieceOnCell(HoverX, HoverY);
	if (Placed != INDEX_NONE)
	{
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Pieces[Placed].ItemIndex);
		return Item ? Item->Name : TEXT("");
	}
	if (Held != INDEX_NONE && GhostUsed.Covers(Cells, HoverX, HoverY))
	{
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(GhostUsed.ItemIndex);
		return Item ? Item->Name : TEXT("");
	}
	return TEXT("");
}

bool FSolidFurnishings::FurnishingIsInFront(
	const float MeshDistance,
	const bool bHasFloor,
	const float FloorDistance)
{
	if (MeshDistance < 0.f)
	{
		return false;
	}
	if (!bHasFloor)
	{
		return true;
	}
	return MeshDistance < FloorDistance;
}

void FSolidFurnishings::HighlightHexes(TArray<SolidStrongholdGrid::FHex>& Out) const
{
	Out.Reset();
	if (!bOn || !bHover)
	{
		return;
	}

	auto Add = [this, &Out](const int32 X, const int32 Y)
	{
		const SolidStrongholdGrid::FHex* Hex = SolidStrongholdFurniture::FindCell(Cells, X, Y);
		if (!Hex)
		{
			return;
		}
		for (const SolidStrongholdGrid::FHex& Have : Out)
		{
			if (Have.Col == X && Have.Row == Y)
			{
				return;
			}
		}
		Out.Add(*Hex);
	};

	if (Held != INDEX_NONE)
	{
		Add(GhostUsed.X, GhostUsed.Y);
		if (const SolidStrongholdGrid::FHex* Span = GhostUsed.SpanCell(Cells))
		{
			Add(Span->Col, Span->Row);
		}
		return;
	}

	const int32 Placed = PieceOnCell(HoverX, HoverY);
	if (Placed != INDEX_NONE)
	{
		Add(Pieces[Placed].X, Pieces[Placed].Y);
		if (const SolidStrongholdGrid::FHex* Span = Pieces[Placed].SpanCell(Cells))
		{
			Add(Span->Col, Span->Row);
		}
		return;
	}
	Add(HoverX, HoverY);
}

FSolidFurnishings::EConfirm FSolidFurnishings::Confirm()
{
	LastPlaced = INDEX_NONE;
	if (!bOn || !bHover)
	{
		return EConfirm::None;
	}
	if (Held != INDEX_NONE)
	{
		if (!CanPlace(GhostUsed))
		{
			return EConfirm::Refused;
		}
		Pieces[Held] = GhostUsed;
		LastPlaced = Held;
		Held = INDEX_NONE;
		CloseBrowser();
		return EConfirm::Placed;
	}

	const int32 Index = PieceOnCell(HoverX, HoverY);
	if (Index != INDEX_NONE)
	{
		Held = Index;
		Home = Pieces[Index];
		GhostUsed = Home;
		GhostUsed.X = HoverX;
		GhostUsed.Y = HoverY;
		CloseBrowser();
		return EConfirm::Lifted;
	}

	if (Blocked(HoverX, HoverY))
	{
		return EConfirm::None;
	}

	bBrowser = true;
	BrowserX = HoverX;
	BrowserY = HoverY;
	return EConfirm::Opened;
}

bool FSolidFurnishings::MoveCatalog(const int32 Steps, const int32 RowCount)
{
	if (!bOn || !bBrowser || Steps == 0 || RowCount <= 0)
	{
		return false;
	}
	int32 Next = Highlight + Steps;
	Next %= RowCount;
	if (Next < 0)
	{
		Next += RowCount;
	}
	Highlight = Next;
	return true;
}

FSolidFurnishings::EConfirm FSolidFurnishings::LiftCatalogOnHover(
	const int32 Row,
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted)
{
	if (!bOn || !bHover || Held != INDEX_NONE)
	{
		return EConfirm::None;
	}
	return TakeCatalogRow(Row, Counted, HoverX, HoverY);
}

FSolidFurnishings::EConfirm FSolidFurnishings::TakeCatalogRow(
	const int32 Row,
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted,
	const int32 X,
	const int32 Y)
{
	const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Row);
	if (!Item)
	{
		return EConfirm::None;
	}
	int32 Count = 0;
	for (const SolidStrongholdFurniture::FPlacedFurnishing& Piece : Counted)
	{
		if (Piece.ItemIndex == Row)
		{
			++Count;
		}
	}
	if (Count >= Item->Limit)
	{
		return EConfirm::Refused;
	}

	SolidStrongholdFurniture::FPlacedFurnishing Added;
	Added.ItemIndex = Row;
	Added.Level = FloorLevel;
	Added.X = X;
	Added.Y = Y;
	Added.RotationDeg = 0.f;
	Added.GiveSlots();
	Pieces.Add(Added);
	Held = Pieces.Num() - 1;
	Home = Added;
	GhostUsed = Added;
	bNewPiece = true;
	LastPlaced = INDEX_NONE;
	CloseBrowser();
	return EConfirm::Lifted;
}

void FSolidFurnishings::Turn(const int32 Steps)
{
	if (!bOn || Held == INDEX_NONE || Steps == 0)
	{
		return;
	}
	GhostUsed.RotationDeg = FMath::UnwindDegrees(
		GhostUsed.RotationDeg + static_cast<float>(Steps) * FacingDeg);
}

bool FSolidFurnishings::PutBack()
{
	if (Held != INDEX_NONE)
	{
		if (bNewPiece)
		{
			Pieces.RemoveAt(Held);
			bNewPiece = false;
		}
		else
		{
			Pieces[Held] = Home;
		}
		Held = INDEX_NONE;
		LastPlaced = INDEX_NONE;
		CloseBrowser();
		return true;
	}
	if (bBrowser)
	{
		CloseBrowser();
		return true;
	}
	return false;
}

void FSolidFurnishings::CloseBrowser()
{
	bBrowser = false;
	Highlight = 0;
}

bool FSolidFurnishings::WritePlaced(TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Furnishings)
{
	if (!Pieces.IsValidIndex(LastPlaced))
	{
		return false;
	}
	if (bNewPiece)
	{
		Furnishings.Add(Pieces[LastPlaced]);
		bNewPiece = false;
		return true;
	}

	const SolidStrongholdFurniture::FPlacedFurnishing& Next = Pieces[LastPlaced];
	for (SolidStrongholdFurniture::FPlacedFurnishing& Have : Furnishings)
	{
		if (Have.ItemIndex != Home.ItemIndex
			|| Have.Level != Home.Level
			|| Have.X != Home.X
			|| Have.Y != Home.Y
			|| !FMath::IsNearlyEqual(Have.RotationDeg, Home.RotationDeg, 0.01f))
		{
			continue;
		}
		Have = Next;
		return true;
	}
	return false;
}

const SolidStrongholdFurniture::FPlacedFurnishing& FSolidFurnishings::PieceAt(const int32 Index) const
{
	return Pieces.IsValidIndex(Index) ? Pieces[Index] : EmptyPiece();
}

bool FSolidFurnishings::DrawOf(const int32 Index, FDraw& Out) const
{
	if (!Pieces.IsValidIndex(Index))
	{
		return false;
	}
	const SolidStrongholdFurniture::FPlacedFurnishing& Used = Index == Held ? GhostUsed : Pieces[Index];
	const SolidStrongholdGrid::FHex* Anchor = SolidStrongholdFurniture::FindCell(Cells, Used.X, Used.Y);
	if (!Anchor)
	{
		return false;
	}
	const SolidStrongholdGrid::FHex* Span = Used.SpanCell(Cells);
	const FVector2D Mid = Span ? (Anchor->Center + Span->Center) * 0.5f : Anchor->Center;
	Out.Local = FVector(Mid.X, Mid.Y, FloorHeight);
	Out.Yaw = Used.RotationDeg;
	Out.bGhost = Index == Held;
	return true;
}

bool FSolidFurnishings::CanPlace(const SolidStrongholdFurniture::FPlacedFurnishing& Candidate) const
{
	const SolidStrongholdGrid::FHex* Anchor = SolidStrongholdFurniture::FindCell(Cells, Candidate.X, Candidate.Y);
	const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Candidate.ItemIndex);
	if (!Anchor || !Item)
	{
		return false;
	}
	const SolidStrongholdGrid::FHex* Span = Candidate.SpanCell(Cells);
	if (!Span)
	{
		return false;
	}
	if (Blocked(Anchor->Col, Anchor->Row) || Blocked(Span->Col, Span->Row))
	{
		return false;
	}
	if (PieceOnCell(Anchor->Col, Anchor->Row) != INDEX_NONE)
	{
		return false;
	}
	if ((Span->Col != Anchor->Col || Span->Row != Anchor->Row)
		&& PieceOnCell(Span->Col, Span->Row) != INDEX_NONE)
	{
		return false;
	}
	return true;
}

bool FSolidFurnishings::Trace(
	const FVector& LocalOrigin,
	const FVector& LocalDirection,
	const float MaxDistanceCm,
	FTrace& Out) const
{
	Out = FTrace();
	if (LocalDirection.IsNearlyZero())
	{
		return false;
	}
	const FVector Direction = LocalDirection.GetSafeNormal();
	if (FMath::Abs(Direction.Z) < KINDA_SMALL_NUMBER)
	{
		return false;
	}
	const float Distance = (FloorHeight - LocalOrigin.Z) / Direction.Z;
	if (Distance < 0.f || Distance > MaxDistanceCm)
	{
		return false;
	}
	Out.bPlane = true;
	Out.Point = LocalOrigin + Direction * Distance;
	Out.Point.Z = FloorHeight;
	const FVector2D Plan(Out.Point.X, Out.Point.Y);
	for (const SolidStrongholdGrid::FHex& Hex : Cells)
	{
		if (SolidStrongholdGrid::PointInHex(Plan, Hex.Center, Hex.YawDeg, Hex.bReflect))
		{
			Out.bCell = true;
			Out.X = Hex.Col;
			Out.Y = Hex.Row;
			break;
		}
	}
	return true;
}

bool FSolidFurnishings::Blocked(const int32 X, const int32 Y) const
{
	if (bHasEntrance && Entrance.Col == X && Entrance.Row == Y)
	{
		return true;
	}
	return bHasCaptain && Captain.Col == X && Captain.Row == Y;
}

int32 FSolidFurnishings::PieceOnCell(const int32 X, const int32 Y) const
{
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		if (Index == Held)
		{
			continue;
		}
		if (Pieces[Index].Covers(Cells, X, Y))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}
