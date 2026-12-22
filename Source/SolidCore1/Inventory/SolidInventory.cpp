#include "SolidInventory.h"
#include "SolidGameMode.h"
#include "SolidGameState.h"
#include "Company/SolidCompany.h"
#include "SolidStronghold.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "UI/SolidUiTheme.h"
#include "UI/SolidUiLook.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Player/SolidClickMove.h"
#include "Strongholds/Furnishings/Actors/SolidFurnishing.h"
#include "Vegetation/SolidForage.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace SolidInventory
{
	/** Gap between worn boxes. */
	inline constexpr float Gap = 12.f;
	/** Gap between the figure and the pack. */
	inline constexpr float SideGap = 64.f;

	inline constexpr float HeadW = 148.f;
	inline constexpr float HeadH = 80.f;
	inline constexpr float TorsoW = 176.f;
	inline constexpr float BodyH = 148.f;
	inline constexpr float BeltH = 48.f;
	inline constexpr float BootsH = 120.f;
	inline constexpr float HandW = 132.f;
	inline constexpr float HandH = 104.f;

	inline constexpr float PackCell = 112.f;
	inline constexpr float PackGap = 10.f;
	/** Height of a Pack, Chest, or worn-slot heading. The box starts one Gap below it. */
	inline constexpr float PackLabelH = 22.f;

	/** Belt is narrower than the body so the waist reads as a belt. */
	inline constexpr float BeltW = 128.f;

	FBox MakeWorn(
		const FLoadout& Loadout,
		const ESlot Slot,
		const float X,
		const float Y,
		const float W,
		const float H,
		const float LabelY)
	{
		FBox Box;
		Box.X = X;
		Box.Y = Y;
		Box.W = W;
		Box.H = H;
		Box.Slot = Slot;
		Box.LabelY = LabelY;
		Box.Label = SlotName(Slot);
		const int32 Index = WornIndex(Slot);
		if (Index != INDEX_NONE)
		{
			Box.Item = SolidItemType::PageLabel(Loadout.Worn[Index].Id(), Loadout.Worn[Index].Count);
		}
		return Box;
	}

	void Layout(const FLoadout& Loadout, FPage& OutPage, const SolidStorage::FContainer* Chest)
	{
		OutPage = FPage();

		const float TorsoX = HandW + Gap;
		const float HeadX = TorsoX + (TorsoW - HeadW) * 0.5f;
		const float Heading = PackLabelH + Gap;
		const float HeadLabelY = 0.f;
		const float HeadY = Heading;
		const float BodyLabelY = HeadY + HeadH + Gap;
		const float BodyY = BodyLabelY + Heading;
		const float HandY = BodyY + (BodyH - HandH) * 0.5f;
		const float HandLabelY = HandY - Heading;
		const float RightX = TorsoX + TorsoW + Gap;
		const float BeltX = TorsoX + (TorsoW - BeltW) * 0.5f;
		const float BeltLabelY = BodyY + BodyH + Gap;
		const float BeltY = BeltLabelY + Heading;
		const float BootsLabelY = BeltY + BeltH + Gap;
		const float BootsY = BootsLabelY + Heading;

		OutPage.Boxes.Add(MakeWorn(Loadout, ESlot::Head, HeadX, HeadY, HeadW, HeadH, HeadLabelY));
		OutPage.Boxes.Add(MakeWorn(Loadout, ESlot::Body, TorsoX, BodyY, TorsoW, BodyH, BodyLabelY));
		OutPage.Boxes.Add(MakeWorn(Loadout, ESlot::OffHand, 0.f, HandY, HandW, HandH, HandLabelY));
		OutPage.Boxes.Add(MakeWorn(Loadout, ESlot::MainHand, RightX, HandY, HandW, HandH, HandLabelY));
		OutPage.Boxes.Add(MakeWorn(Loadout, ESlot::Belt, BeltX, BeltY, BeltW, BeltH, BeltLabelY));
		OutPage.Boxes.Add(MakeWorn(Loadout, ESlot::Boots, TorsoX, BootsY, TorsoW, BootsH, BootsLabelY));

		const float DollRight = RightX + HandW;
		const float DollBottom = BootsY + BootsH;
		const float PackX = DollRight + SideGap;
		const float GridY = PackLabelH + Gap;
		const float GridW = PackColumns * PackCell + (PackColumns - 1) * PackGap;
		const float GridH = PackRows * PackCell + (PackRows - 1) * PackGap;

		for (int32 Row = 0; Row < PackRows; ++Row)
		{
			for (int32 Column = 0; Column < PackColumns; ++Column)
			{
				FBox Box;
				Box.bPack = true;
				Box.Column = Column;
				Box.Row = Row;
				Box.X = PackX + Column * (PackCell + PackGap);
				Box.Y = GridY + Row * (PackCell + PackGap);
				Box.W = PackCell;
				Box.H = PackCell;
				const int32 Index = PackIndex(Column, Row);
				if (Index != INDEX_NONE)
				{
					Box.Item = SolidItemType::PageLabel(Loadout.Pack[Index].Id(), Loadout.Pack[Index].Count);
				}
				OutPage.Boxes.Add(Box);
			}
		}

		OutPage.PackX = PackX;
		OutPage.PackLabelY = 0.f;
		OutPage.PackGridW = GridW;
		float ContentRight = PackX + GridW;
		float ContentBottom = FMath::Max(DollBottom, GridY + GridH);

		if (Chest)
		{
			const float ChestX = ContentRight + SideGap;
			const float ChestGridW = SolidStorage::Columns * PackCell + (SolidStorage::Columns - 1) * PackGap;
			const float ChestGridH = SolidStorage::Rows * PackCell + (SolidStorage::Rows - 1) * PackGap;
			for (int32 Row = 0; Row < SolidStorage::Rows; ++Row)
			{
				for (int32 Column = 0; Column < SolidStorage::Columns; ++Column)
				{
					FBox Box;
					Box.bChest = true;
					Box.Column = Column;
					Box.Row = Row;
					Box.X = ChestX + Column * (PackCell + PackGap);
					Box.Y = GridY + Row * (PackCell + PackGap);
					Box.W = PackCell;
					Box.H = PackCell;
					const int32 Index = SolidStorage::Index(Column, Row);
					if (Index != INDEX_NONE)
					{
						Box.Item = SolidItemType::PageLabel(Chest->Slots[Index].Id(), Chest->Slots[Index].Count);
					}
					OutPage.Boxes.Add(Box);
				}
			}
			OutPage.bShowChest = true;
			OutPage.ChestX = ChestX;
			OutPage.ChestLabelY = 0.f;
			OutPage.ChestGridW = ChestGridW;
			ContentRight = ChestX + ChestGridW;
			ContentBottom = FMath::Max(ContentBottom, GridY + ChestGridH);
		}

		// A short bar, centered on the row, smaller than a slot in both directions.
		const float CraftButtonW = 96.f;
		const float CraftButtonH = 36.f;
		const float RowW = CraftCount * PackCell + (CraftCount - 1) * PackGap + PackGap + CraftButtonW;
		if (RowW > ContentRight)
		{
			ContentRight = RowW;
		}
		const float RowX = ContentRight - RowW;
		const float RowY = ContentBottom + Gap;
		for (int32 Index = 0; Index < CraftCount; ++Index)
		{
			FBox Box;
			Box.bCraft = true;
			Box.Slot = ESlot::Count;
			Box.Column = Index;
			Box.X = RowX + Index * (PackCell + PackGap);
			Box.Y = RowY;
			Box.W = PackCell;
			Box.H = PackCell;
			Box.Item = SolidItemType::PageLabel(Loadout.Craft[Index].Id(), Loadout.Craft[Index].Count);
			OutPage.Boxes.Add(Box);
		}
		OutPage.CraftButtonX = RowX + CraftCount * (PackCell + PackGap);
		OutPage.CraftButtonY = RowY + (PackCell - CraftButtonH) * 0.5f;
		OutPage.CraftButtonW = CraftButtonW;
		OutPage.CraftButtonH = CraftButtonH;
		OutPage.bCraftEnabled = CraftButtonEnabled(Loadout);
		ContentBottom = RowY + PackCell;

		OutPage.ContentW = ContentRight;
		OutPage.ContentH = ContentBottom;
	}
}

int32 FSolidInventory::GetContainer() const
{
	return Container;
}

void FSolidInventory::SetContainer(const int32 Index)
{
	Container = Index;
	Widget.Reset();
}

void FSolidInventory::ShowContainer(const int32 Index, UWorld* LiveWorld)
{
	SetContainer(Index);
	Refresh(LiveWorld);
}

void FSolidInventory::CycleContainer(const int32 Delta, const int32 Count)
{
	if (!IsOpen() || Delta == 0 || Count <= 1)
	{
		return;
	}
	const int32 Next = SolidStorage::StepContainer(Container, Delta, Count);
	if (Next == Container)
	{
		return;
	}
	CancelDrag();
	SetContainer(Next);
}

bool FSolidInventory::IsDragging() const
{
	return bDragging;
}

const SolidInventory::FSlotHit& FSolidInventory::GetDragFrom() const
{
	return DragFrom;
}

const FString& FSolidInventory::GetDragName() const
{
	return DragName;
}

bool FSolidInventory::IsCraftPressed() const
{
	return bCraftPressed;
}

void FSolidInventory::SetCraftPressed(const bool bPressed)
{
	bCraftPressed = bPressed;
}

void FSolidInventory::Open()
{
	Container = 0;
	CancelDrag();
	FSolidUiPanel::Open();
	Widget.Reset();
}

void FSolidInventory::AfterShow(UWorld* LiveWorld)
{
	Refresh(LiveWorld);
}

void FSolidInventory::Close()
{
	Container = 0;
	CancelDrag();
	SlotWidgets.Reset();
	CraftButton.Reset();
	PreviousMark.Reset();
	NextMark.Reset();
	Widget.Reset();
	FSolidUiPanel::Close();
}

void FSolidInventory::BeginDrag(const SolidInventory::FSlotHit& From, const FString& Name)
{
	bDragging = true;
	DragFrom = From;
	DragName = Name;
	bCraftPressed = false;
}

void FSolidInventory::CancelDrag()
{
	bDragging = false;
	DragFrom = SolidInventory::FSlotHit();
	DragName.Reset();
	bCraftPressed = false;
	Widget.Reset();
}

bool FSolidInventory::HidesPointer() const
{
	return IsDragging();
}

void FSolidInventory::PointerAbsolute(float& X, float& Y) const
{
	if (FSlateApplication::IsInitialized())
	{
		const FVector2D Cursor = FSlateApplication::Get().GetCursorPos();
		X = Cursor.X;
		Y = Cursor.Y;
	}
}

FMargin FSolidInventory::DragGhostPadding() const
{
	FVector2D Cursor = FVector2D::ZeroVector;
	if (FSlateApplication::IsInitialized())
	{
		Cursor = FSlateApplication::Get().GetCursorPos();
	}
	return FMargin(Cursor.X + 12.f, Cursor.Y + 12.f, 0.f, 0.f);
}

bool FSolidInventory::HitAt(const float X, const float Y, SolidInventory::FSlotHit& OutHit) const
{
	OutHit = SolidInventory::FSlotHit();
	for (int32 Index = 0; Index < SlotWidgets.Num() && Index < Page.Boxes.Num(); ++Index)
	{
		if (!SolidUiLook::Contains(SlotWidgets[Index], X, Y))
		{
			continue;
		}
		const SolidInventory::FBox& Box = Page.Boxes[Index];
		OutHit.bHit = true;
		OutHit.bChest = Box.bChest;
		OutHit.bPack = Box.bPack;
		OutHit.bCraft = Box.bCraft;
		OutHit.Slot = Box.Slot;
		OutHit.Column = Box.Column;
		OutHit.Row = Box.Row;
		if (Box.bChest)
		{
			OutHit.Index = SolidStorage::Index(Box.Column, Box.Row);
		}
		else if (Box.bPack)
		{
			OutHit.Index = SolidInventory::PackIndex(Box.Column, Box.Row);
		}
		else if (Box.bCraft)
		{
			OutHit.Index = Box.Column;
		}
		else
		{
			OutHit.Index = SolidInventory::WornIndex(Box.Slot);
		}
		return true;
	}
	return false;
}

bool FSolidInventory::Refresh(UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}

	USolidGameState* State = nullptr;
	const ASolidGameMode* GameMode = nullptr;
	if (LiveWorld)
	{
		GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>();
		if (GameMode)
		{
			State = GameMode->GetConfiguration();
		}
	}
	if (!State)
	{
		State = NewObject<USolidGameState>();
	}

	const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	bChestOpen = GameMode
		&& SolidStrongholdTransition::CompanyChestOpen(
			*State,
			Stronghold,
			GameMode->IsInStronghold());
	StorageCount = bChestOpen && Stronghold ? Stronghold->StorageCount() : 0;
	if (!bChestOpen || StorageCount <= 0)
	{
		Container = 0;
	}
	else if (Container < 0 || Container >= StorageCount)
	{
		Container = 0;
	}
	const SolidStrongholdFurniture::FPlacedFurnishing* Piece = StorageCount > 0 && Stronghold
		? Stronghold->StorageAt(Container)
		: nullptr;
	const SolidStorage::FContainer Chest = Piece ? Piece->Container() : SolidStorage::FContainer();
	SolidInventory::FPage Next;
	SolidInventory::Layout(State->Inventory, Next, Piece ? &Chest : nullptr);
	ChestHeading = SolidStorage::ContainerHeading(Container + 1, StorageCount);
	Page = Next;
	Widget.Reset();
	BuildWidget();
	return true;
}

void FSolidInventory::Press(float X, float Y, UWorld* LiveWorld)
{
	PointerAbsolute(X, Y);
	SetCraftPressed(false);
	if (SolidUiLook::Contains(PreviousMark, X, Y))
	{
		CycleContainer(-1, StorageCount);
		Refresh(LiveWorld);
		return;
	}
	if (SolidUiLook::Contains(NextMark, X, Y))
	{
		CycleContainer(1, StorageCount);
		Refresh(LiveWorld);
		return;
	}
	if (SolidUiLook::Contains(CraftButton, X, Y))
	{
		SetCraftPressed(Page.bCraftEnabled);
		return;
	}
	SolidInventory::FSlotHit Hit;
	if (!HitAt(X, Y, Hit) || !Hit.bHit)
	{
		return;
	}
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	const USolidGameState* State = GameMode ? GameMode->GetConfiguration() : nullptr;
	if (!State)
	{
		return;
	}
	SolidStorage::FContainer Chest;
	const SolidStorage::FContainer* ChestPtr = nullptr;
	if (bChestOpen)
	{
		if (const USolidCompany* Company = GameMode->GetCompany())
		{
			if (const FSolidStronghold* Stronghold = Company->GetStronghold())
			{
				if (const SolidStrongholdFurniture::FPlacedFurnishing* Piece = Stronghold->StorageAt(Container))
				{
					Chest = Piece->Container();
					ChestPtr = &Chest;
				}
			}
		}
	}
	const FSolidItem* Item = SolidInventory::ItemAt(State->Inventory, ChestPtr, Hit);
	if (!Item)
	{
		return;
	}
	BeginDrag(Hit, SolidItemType::PageLabel(Item->Id(), Item->Count));
	Refresh(LiveWorld);
}

void FSolidInventory::Release(float X, float Y, UWorld* LiveWorld)
{
	PointerAbsolute(X, Y);
	if (IsCraftPressed())
	{
		SetCraftPressed(false);
		if (!Page.bCraftEnabled || !SolidUiLook::Contains(CraftButton, X, Y))
		{
			return;
		}
		if (ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr)
		{
			GameMode->CraftFromInventory();
		}
		Refresh(LiveWorld);
		return;
	}
	if (!IsDragging())
	{
		return;
	}
	const SolidInventory::FSlotHit From = DragFrom;
	const bool bOpenChest = bChestOpen;
	CancelDrag();
	SolidInventory::FSlotHit Hit;
	if (!HitAt(X, Y, Hit) || !Hit.bHit)
	{
		Refresh(LiveWorld);
		return;
	}
	if (ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr)
	{
		GameMode->MoveCarriedItem(From, Hit, bOpenChest, Container);
	}
	Refresh(LiveWorld);
}

bool FSolidInventory::Poll(UWorld* LiveWorld, const bool bDown)
{
	if (!IsOpen())
	{
		CancelDrag();
		bPointerWasDown = bDown;
		return false;
	}

	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	float X = 0.f;
	float Y = 0.f;
	bool bHasPoint = PC && PC->GetMousePosition(X, Y);
	if (!bHasPoint && LiveWorld)
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			FVector2D Position = FVector2D::ZeroVector;
			if (Viewport->GetMousePosition(Position))
			{
				X = Position.X;
				Y = Position.Y;
				bHasPoint = true;
			}
		}
	}
	if (bDown && !bPointerWasDown && bHasPoint)
	{
		Press(X, Y, LiveWorld);
	}
	else if (!bDown && bPointerWasDown)
	{
		if (bHasPoint)
		{
			Release(X, Y, LiveWorld);
		}
		else
		{
			CancelDrag();
		}
	}
	bPointerWasDown = bDown;
	return true;
}

bool FSolidInventory::HandleKey(const FKey Key, UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}

	int32 Delta = 0;
	if (Key == EKeys::PageUp || Key == EKeys::Gamepad_LeftShoulder)
	{
		Delta = -1;
	}
	else if (Key == EKeys::PageDown || Key == EKeys::Gamepad_RightShoulder)
	{
		Delta = 1;
	}
	else
	{
		return false;
	}

	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return false;
	}
	const USolidGameState* Configuration = GameMode->GetConfiguration();
	const USolidCompany* Company = GameMode->GetCompany();
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	const bool bShowChest = Configuration
		&& SolidStrongholdTransition::CompanyChestOpen(
			*Configuration,
			Stronghold,
			GameMode->IsInStronghold());
	const int32 ContainerCount = bShowChest && Stronghold ? Stronghold->StorageCount() : 0;
	CycleContainer(Delta, ContainerCount);
	Refresh(LiveWorld);
	return true;
}

bool FSolidInventory::IsLaunchClick(
	const float X,
	const float Y,
	const FVector& Origin,
	const FVector& Direction,
	UWorld* LiveWorld)
{
	(void)X;
	(void)Y;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || GameMode->IsArrangingFurniture())
	{
		return false;
	}
	const USolidGameState* Configuration = GameMode->GetConfiguration();
	const USolidCompany* Company = GameMode->GetCompany();
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	if (!Configuration || !Stronghold
		|| !SolidStrongholdTransition::CompanyChestOpen(
			*Configuration,
			Stronghold,
			GameMode->IsInStronghold()))
	{
		return false;
	}

	float BestCm = TNumericLimits<float>::Max();
	int32 BestIndex = INDEX_NONE;
	for (TActorIterator<ASolidFurnishing> Piece(LiveWorld); Piece; ++Piece)
	{
		if (!Piece->HasPlacement() || Piece->IsGhost())
		{
			continue;
		}
		const int32 Index = Stronghold->StorageIndex(Piece->GetPlacement());
		if (Index == INDEX_NONE)
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Parts;
		Piece->GetComponents(Parts);
		for (const UStaticMeshComponent* Part : Parts)
		{
			if (!Part)
			{
				continue;
			}
			const FBox Box = Part->CalcBounds(Part->GetComponentTransform()).GetBox();
			float DistanceCm = 0.f;
			if (!SolidForage::RayBoxDistance(Origin, Direction, Box, SolidClickMove::MaxRayCm, DistanceCm))
			{
				continue;
			}
			if (DistanceCm < BestCm)
			{
				BestCm = DistanceCm;
				BestIndex = Index;
			}
		}
	}
	if (BestIndex == INDEX_NONE)
	{
		return false;
	}
	ShowContainer(BestIndex, LiveWorld);
	return true;
}

void FSolidInventory::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateFontInfo Font = SolidUiLook::Font();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	SlotWidgets.Reset();
	SlotWidgets.SetNum(Page.Boxes.Num());

	auto SlotBox = [this, &Palette, Font, White](const int32 Index) -> TSharedRef<SWidget>
	{
		const SolidInventory::FBox& Box = Page.Boxes[Index];
		TSharedRef<SWidget> Cell = SNew(SBox)
			.MinDesiredWidth(Box.W)
			.MinDesiredHeight(Box.H)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(White)
				.BorderBackgroundColor(Palette.Bronze)
				.Padding(FMargin(2.f))
				[
					SNew(SBorder)
					.BorderImage(White)
					.BorderBackgroundColor(Palette.Recess)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SolidUiLook::Line(Box.Item.IsEmpty() ? FString(TEXT(" ")) : Box.Item, Palette.Ink, Font)
					]
				]
			];
		SlotWidgets[Index] = Cell;
		if (!Box.bPack && !Box.bChest && !Box.bCraft)
		{
			TSharedRef<SVerticalBox> Worn = SNew(SVerticalBox);
			Worn->AddSlot().AutoHeight().HAlign(HAlign_Center)
				[SolidUiLook::Line(Box.Label, Palette.Title, Font)];
			Worn->AddSlot().AutoHeight()[Cell];
			return Worn;
		}
		return Cell;
	};

	TSharedRef<SVerticalBox> Worn = SNew(SVerticalBox);
	TSharedRef<SHorizontalBox> Hands = SNew(SHorizontalBox);
	TSharedRef<SVerticalBox> Pack = SNew(SVerticalBox);
	TSharedRef<SVerticalBox> Chest = SNew(SVerticalBox);
	TSharedRef<SHorizontalBox> PackGrid = SNew(SHorizontalBox);
	TArray<TSharedRef<SVerticalBox>> PackColumns;
	for (int32 Column = 0; Column < SolidInventory::PackColumns; ++Column)
	{
		PackColumns.Add(SNew(SVerticalBox));
	}
	TArray<TSharedRef<SVerticalBox>> ChestColumns;
	Pack->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[SolidUiLook::Line(SolidInventory::PackTitle, Palette.Title, Font)];

	TSharedRef<SHorizontalBox> ChestHeadingRow = SNew(SHorizontalBox);
	if (Page.bShowChest)
	{
		PreviousMark = SolidUiLook::UnselectedButton(TEXT("<"), FOnClicked::CreateLambda([]() { return FReply::Handled(); }));
		NextMark = SolidUiLook::UnselectedButton(TEXT(">"), FOnClicked::CreateLambda([]() { return FReply::Handled(); }));
		ChestHeadingRow->AddSlot().AutoWidth()[PreviousMark.ToSharedRef()];
		ChestHeadingRow->AddSlot().FillWidth(1.f).HAlign(HAlign_Center)
			[SolidUiLook::Line(ChestHeading, Palette.Title, Font)];
		ChestHeadingRow->AddSlot().AutoWidth()[NextMark.ToSharedRef()];
		Chest->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))[ChestHeadingRow];
		for (int32 Column = 0; Column < SolidStorage::Columns; ++Column)
		{
			ChestColumns.Add(SNew(SVerticalBox));
		}
	}
	else
	{
		PreviousMark.Reset();
		NextMark.Reset();
	}

	TSharedRef<SHorizontalBox> CraftRow = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < Page.Boxes.Num(); ++Index)
	{
		const SolidInventory::FBox& Box = Page.Boxes[Index];
		TSharedRef<SWidget> Cell = SlotBox(Index);
		if (Box.bPack)
		{
			if (PackColumns.IsValidIndex(Box.Column))
			{
				PackColumns[Box.Column]->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))[Cell];
			}
		}
		else if (Box.bChest)
		{
			if (ChestColumns.IsValidIndex(Box.Column))
			{
				ChestColumns[Box.Column]->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))[Cell];
			}
		}
		else if (Box.bCraft)
		{
			CraftRow->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 6.f, 0.f))[Cell];
		}
		else if (Box.Slot == SolidInventory::ESlot::OffHand || Box.Slot == SolidInventory::ESlot::MainHand)
		{
			Hands->AddSlot().AutoWidth().Padding(FMargin(4.f, 0.f))[Cell];
		}
		else
		{
			Worn->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 0.f, 0.f, 6.f))[Cell];
		}
	}
	for (const TSharedRef<SVerticalBox>& Column : PackColumns)
	{
		PackGrid->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 6.f, 0.f))[Column];
	}
	Pack->AddSlot().AutoHeight()[PackGrid];
	if (Page.bShowChest)
	{
		TSharedRef<SHorizontalBox> ChestGrid = SNew(SHorizontalBox);
		for (const TSharedRef<SVerticalBox>& Column : ChestColumns)
		{
			ChestGrid->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 6.f, 0.f))[Column];
		}
		Chest->AddSlot().AutoHeight()[ChestGrid];
	}

	CraftButton = Page.bCraftEnabled
		? SolidUiLook::UnselectedButton(SolidInventory::CraftButtonLabel, FOnClicked::CreateLambda([]() { return FReply::Handled(); }))
		: SolidUiLook::DisabledButton(SolidInventory::CraftButtonLabel);
	CraftRow->AddSlot().AutoWidth().VAlign(VAlign_Center)[CraftButton.ToSharedRef()];

	TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	TSharedRef<SVerticalBox> Figure = SNew(SVerticalBox);
	Figure->AddSlot().AutoHeight()[Worn];
	Figure->AddSlot().AutoHeight().HAlign(HAlign_Center)[Hands];
	Columns->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 24.f, 0.f))[Figure];
	Columns->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 24.f, 0.f))[Pack];
	if (Page.bShowChest)
	{
		Columns->AddSlot().AutoWidth()[Chest];
	}

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Body->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))
		[SolidUiLook::Line(SolidInventory::Title, Palette.Title, SolidUiLook::TitleFont())];
	Body->AddSlot().AutoHeight()[Columns];
	Body->AddSlot().AutoHeight().Padding(FMargin(0.f, 12.f, 0.f, 0.f))[CraftRow];
	Body->AddSlot().AutoHeight().Padding(FMargin(0.f, 8.f, 0.f, 0.f))
		[SolidUiLook::Line(SolidInventory::CloseHint, Palette.Hint, Font)];

	TSharedRef<SWidget> Panel = SolidUiLook::MenuPanel(Body);
	if (bDragging && !DragName.IsEmpty())
	{
		Widget = SNew(SOverlay)
			.Cursor(EMouseCursor::None)
			+ SOverlay::Slot()
			[
				Panel
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			.Padding(TAttribute<FMargin>::CreateLambda([this]()
			{
				return DragGhostPadding();
			}))
			[
				SNew(SBox)
				.Visibility(EVisibility::HitTestInvisible)
				[
					SolidUiLook::SelectedLine(DragName)
				]
			];
	}
	else
	{
		Widget = Panel;
	}
}
