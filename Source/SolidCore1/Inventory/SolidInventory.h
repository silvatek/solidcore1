#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Crafting/SolidRecipe.h"
#include "Inventory/SolidItemType.h"
#include "Inventory/SolidStorage.h"
#include "Journal/SolidJournal.h"
#include "UI/SolidUiPanel.h"

/**
 * Captain's inventory. Worn boxes follow a person. The pack is a grid beside them.
 * A box stores one item. A count above one is a stack. The page shows that item's name.
 * / opens the page. F10, then Inventory, opens it too.
 */
namespace SolidInventory
{
	inline constexpr const TCHAR* Title = TEXT("Inventory");
	inline constexpr const TCHAR* PackTitle = TEXT("Pack");
	inline constexpr const TCHAR* CraftButtonLabel = TEXT("Craft");
	inline constexpr const TCHAR* CloseHint = TEXT("/ to close");
	inline constexpr const TCHAR* ToggleKeyLabel = TEXT("/");

	enum class ESlot : uint8
	{
		Head,
		Body,
		Boots,
		OffHand,
		MainHand,
		Belt,
		Count
	};

	inline constexpr int32 WornCount = static_cast<int32>(ESlot::Count);
	/** Width, then height. Six cells. */
	inline constexpr int32 PackColumns = 2;
	inline constexpr int32 PackRows = 3;
	inline constexpr int32 PackCount = PackColumns * PackRows;
	/** One cell for each material a recipe can list. */
	inline constexpr int32 CraftCount = SolidCrafting::MaxInputs;

	inline const TCHAR* SlotName(const ESlot Slot)
	{
		switch (Slot)
		{
		case ESlot::Head: return TEXT("Head");
		case ESlot::Body: return TEXT("Body");
		case ESlot::Boots: return TEXT("Boots");
		case ESlot::OffHand: return TEXT("Off hand");
		case ESlot::MainHand: return TEXT("Main hand");
		case ESlot::Belt: return TEXT("Belt");
		default: return TEXT("");
		}
	}

	/** View on Xbox, Create on PlayStation. The same toggle as /. */
	inline FKey ControllerToggleKey()
	{
		return EKeys::Gamepad_Special_Left;
	}

	/** True for /, and for View / Create. Shift+/ is ?, so a shifted slash is not the toggle. */
	inline bool IsToggleKey(const FKey& Key, const bool bShiftDown)
	{
		if (Key == ControllerToggleKey())
		{
			return true;
		}
		return Key == EKeys::Slash && !bShiftDown;
	}

	struct FLoadout
	{
		/** One item in each worn box. An empty item is an empty box. */
		FSolidItem Worn[WornCount];
		FSolidItem Pack[PackCount];
		/** Crafting slots on the inventory page. Empty until an item is dragged in. */
		FSolidItem Craft[CraftCount];
	};

	inline void WriteWorn(FLoadout& Loadout, const int32 Index, const FSolidItem& Item)
	{
		if (Index < 0 || Index >= WornCount)
		{
			return;
		}
		Loadout.Worn[Index] = Item.IsEmpty() ? FSolidItem() : Item;
	}

	inline void WriteWorn(FLoadout& Loadout, const int32 Index, const TCHAR* ItemId, const int32 Count)
	{
		WriteWorn(Loadout, Index, FSolidItem::FromId(ItemId, Count));
	}

	inline void WritePack(FLoadout& Loadout, const int32 Index, const FSolidItem& Item)
	{
		if (Index < 0 || Index >= PackCount)
		{
			return;
		}
		Loadout.Pack[Index] = Item.IsEmpty() ? FSolidItem() : Item;
	}

	inline void WritePack(FLoadout& Loadout, const int32 Index, const TCHAR* ItemId, const int32 Count)
	{
		WritePack(Loadout, Index, FSolidItem::FromId(ItemId, Count));
	}

	inline void WriteCraft(FLoadout& Loadout, const int32 Index, const FSolidItem& Item)
	{
		if (Index < 0 || Index >= CraftCount)
		{
			return;
		}
		Loadout.Craft[Index] = Item.IsEmpty() ? FSolidItem() : Item;
	}

	inline void WriteCraft(FLoadout& Loadout, const int32 Index, const TCHAR* ItemId, const int32 Count)
	{
		WriteCraft(Loadout, Index, FSolidItem::FromId(ItemId, Count));
	}

	/** What the captain is wearing when a play session starts. Boots and the pack are empty. */
	inline FLoadout StartingLoadout()
	{
		FLoadout Loadout;
		WriteWorn(Loadout, static_cast<int32>(ESlot::Head), SolidItemType::IdDentedHelmet, 1);
		WriteWorn(Loadout, static_cast<int32>(ESlot::Body), SolidItemType::IdRags, 1);
		WriteWorn(Loadout, static_cast<int32>(ESlot::MainHand), SolidItemType::IdCrudeSpear, 1);
		return Loadout;
	}

	inline int32 WornIndex(const ESlot Slot)
	{
		const int32 Index = static_cast<int32>(Slot);
		if (Index < 0 || Index >= WornCount)
		{
			return INDEX_NONE;
		}
		return Index;
	}

	inline int32 PackIndex(const int32 Column, const int32 Row)
	{
		if (Column < 0 || Column >= PackColumns || Row < 0 || Row >= PackRows)
		{
			return INDEX_NONE;
		}
		return Row * PackColumns + Column;
	}

	/**
	 * Armor fits only the body, and the body accepts only armour.
	 * A helmet fits only the head, boots only the boots, and a belt only the belt.
	 * A weapon, a tool, food, and a material fit any worn box except the body.
	 */
	inline bool WornSlotAccepts(const ESlot Slot, const ESolidItemKind Kind)
	{
		switch (Kind)
		{
		case ESolidItemKind::Armor:
			return Slot == ESlot::Body;
		case ESolidItemKind::Helmet:
			return Slot == ESlot::Head;
		case ESolidItemKind::Boots:
			return Slot == ESlot::Boots;
		case ESolidItemKind::Belt:
			return Slot == ESlot::Belt;
		default:
			return Slot != ESlot::Body;
		}
	}

	/**
	 * Store an item in a worn box.
	 * A null or empty id clears it. The body refuses that clear and keeps its armour.
	 * An id that is not in the catalog is refused.
	 * False when the slot is not a worn box, the id is unknown, or the kind does not fit.
	 */
	inline bool PlaceWorn(FLoadout& Loadout, const ESlot Slot, const TCHAR* ItemId)
	{
		const int32 Index = WornIndex(Slot);
		if (Index == INDEX_NONE)
		{
			return false;
		}
		if (!ItemId || !ItemId[0])
		{
			if (Slot == ESlot::Body)
			{
				return false;
			}
			WriteWorn(Loadout, Index, FSolidItem());
			return true;
		}
		const FSolidItemType* ItemType = SolidItemType::FindById(ItemId);
		if (!ItemType || !WornSlotAccepts(Slot, ItemType->Type))
		{
			return false;
		}
		WriteWorn(Loadout, Index, FSolidItem::Make(*ItemType, 1, FSolidItem::StartingDraw));
		return true;
	}

	/**
	 * Store an item in one pack cell.
	 * A null or empty id clears it. An id that is not in the catalog is refused.
	 * False when the cell is outside the grid, or the id is unknown.
	 */
	inline bool PlacePack(FLoadout& Loadout, const int32 Column, const int32 Row, const TCHAR* ItemId)
	{
		const int32 Index = PackIndex(Column, Row);
		if (Index == INDEX_NONE)
		{
			return false;
		}
		if (!ItemId || !ItemId[0])
		{
			WritePack(Loadout, Index, FSolidItem());
			return true;
		}
		const FSolidItemType* ItemType = SolidItemType::FindById(ItemId);
		if (!ItemType)
		{
			return false;
		}
		WritePack(Loadout, Index, FSolidItem::Make(*ItemType, 1, FSolidItem::StartingDraw));
		return true;
	}

	/**
	 * Add one of an item to the pack.
	 * The first same-id stack under MaxStacked takes it. A weapon has a Power, so it never joins a stack.
	 * Otherwise the first empty cell does.
	 * False when the id is unknown, or every stack of that item is full and no cell is empty.
	 * Worn boxes and crafting slots stay as they were.
	 */
	inline bool InsertPack(FLoadout& Loadout, const TCHAR* ItemId)
	{
		const FSolidItemType* ItemType = SolidItemType::FindById(ItemId);
		if (!ItemType)
		{
			return false;
		}

		for (int32 Index = 0; Index < PackCount; ++Index)
		{
			FSolidItem& Slot = Loadout.Pack[Index];
			if (Slot.IsEmpty() || !Slot.Is(ItemType->Id) || Slot.HasPower())
			{
				continue;
			}
			if (ItemType->MaxStacked > 0 && Slot.Count >= ItemType->MaxStacked)
			{
				continue;
			}
			Slot.Count += 1;
			return true;
		}

		for (int32 Index = 0; Index < PackCount; ++Index)
		{
			if (!Loadout.Pack[Index].IsEmpty())
			{
				continue;
			}
			WritePack(Loadout, Index, FSolidItem::Make(*ItemType, 1, FSolidItem::StartingDraw));
			return true;
		}
		return false;
	}

	/** Empty every worn box and every pack cell, then put Rags on the body. */
	inline void Clear(FLoadout& Loadout)
	{
		for (int32 Index = 0; Index < WornCount; ++Index)
		{
			WriteWorn(Loadout, Index, FSolidItem());
		}
		for (int32 Index = 0; Index < PackCount; ++Index)
		{
			WritePack(Loadout, Index, FSolidItem());
		}
		for (int32 Index = 0; Index < CraftCount; ++Index)
		{
			WriteCraft(Loadout, Index, FSolidItem());
		}
		const int32 Body = WornIndex(ESlot::Body);
		if (Body != INDEX_NONE)
		{
			WriteWorn(Loadout, Body, SolidItemType::IdRags, 1);
		}
	}

	/** One box on the page, in content pixels. The origin is the top-left of the figure. */
	struct FBox
	{
		float X = 0.f;
		float Y = 0.f;
		float W = 0.f;
		float H = 0.f;
		ESlot Slot = ESlot::Head;
		int32 Column = 0;
		int32 Row = 0;
		bool bPack = false;
		/** A cell of the open storage container. The cave chest. */
		bool bChest = false;
		/** A crafting slot. Any item can sit here. The Craft button is separate. */
		bool bCraft = false;
		/** Top of the slot name. Worn boxes only. The name sits above the box, like Pack and Chest. */
		float LabelY = 0.f;
		FString Label;
		FString Item;
	};

	struct FPage
	{
		float ContentW = 0.f;
		float ContentH = 0.f;
		/** Left edge of the pack grid. The heading sits on this edge, above the cells. */
		float PackX = 0.f;
		float PackLabelY = 0.f;
		float PackGridW = 0.f;
		/** The cave chest, to the right of the pack. Absent when Chest is null. */
		bool bShowChest = false;
		float ChestX = 0.f;
		float ChestLabelY = 0.f;
		float ChestGridW = 0.f;
		/** The Craft button, to the right of the crafting slots. On when a known recipe fits and the pack has room. */
		float CraftButtonX = 0.f;
		float CraftButtonY = 0.f;
		float CraftButtonW = 0.f;
		float CraftButtonH = 0.f;
		bool bCraftEnabled = false;
		TArray<FBox> Boxes;
	};

	/** One previous or next mark on the chest heading row, in content pixels. */
	struct FHeadingMark
	{
		bool bShow = false;
		float X = 0.f;
		float Y = 0.f;
		float W = 0.f;
		float H = 0.f;
	};

	/** Previous and next marks. Both stay hidden when the stronghold has one container. */
	struct FHeadingMarks
	{
		FHeadingMark Previous;
		FHeadingMark Next;
	};

	inline bool HitHeadingMark(const FHeadingMark& Mark, const float X, const float Y)
	{
		return Mark.bShow
			&& X >= Mark.X
			&& Y >= Mark.Y
			&& X < Mark.X + Mark.W
			&& Y < Mark.Y + Mark.H;
	}

	/**
	 * Marks on the chest heading row. Absent when the stronghold has one container.
	 * The boxes sit at the ends of that row, above the slots.
	 */
	inline FHeadingMarks HeadingMarks(
		const float Left,
		const float LabelY,
		const float GridW,
		const float MarkW,
		const float MarkH,
		const int32 ContainerCount)
	{
		FHeadingMarks Marks;
		if (ContainerCount < 2 || MarkW <= 0.f || MarkH <= 0.f || GridW < MarkW * 2.f)
		{
			return Marks;
		}
		Marks.Previous.bShow = true;
		Marks.Previous.X = Left;
		Marks.Previous.Y = LabelY;
		Marks.Previous.W = MarkW;
		Marks.Previous.H = MarkH;
		Marks.Next.bShow = true;
		Marks.Next.X = Left + GridW - MarkW;
		Marks.Next.Y = LabelY;
		Marks.Next.W = MarkW;
		Marks.Next.H = MarkH;
		return Marks;
	}

	/** Where a pointer landed on the page, in content pixels. */
	struct FSlotHit
	{
		bool bHit = false;
		bool bChest = false;
		bool bPack = false;
		bool bCraft = false;
		ESlot Slot = ESlot::Head;
		int32 Column = 0;
		int32 Row = 0;
		int32 Index = INDEX_NONE;
	};

	/** Top-left of the page content on the canvas. The board math matches the drawn inventory. */
	struct FView
	{
		float OriginX = 0.f;
		float OriginY = 0.f;
	};

	/**
	 * Head, body, and boots in a column, the off hand and the main hand beside the body, belt at the waist, pack to the right.
	 * Each worn name sits above its box. Chest, when set, adds that container to the right of the pack.
	 * Four crafting slots and a Craft button sit on the bottom right.
	 * The button is on when a known recipe fits those slots and the pack has an empty cell.
	 */
	void Layout(const FLoadout& Loadout, FPage& OutPage, const SolidStorage::FContainer* Chest = nullptr);

	/**
	 * How many of each crafting stack would remain after this recipe.
	 * Slot order does not matter. Extra items do not block a match. An unknown recipe does not fit.
	 * False leaves OutLeft untouched.
	 */
	inline bool PlanCraftConsumption(const FLoadout& Loadout, const FSolidRecipe& Recipe, int32* OutLeft)
	{
		if (!Recipe.bKnown || Recipe.InputCount <= 0 || !OutLeft)
		{
			return false;
		}
		int32 Left[CraftCount];
		for (int32 Slot = 0; Slot < CraftCount; ++Slot)
		{
			Left[Slot] = Loadout.Craft[Slot].IsEmpty() ? 0 : Loadout.Craft[Slot].Count;
		}
		const int32 Inputs = FMath::Min(Recipe.InputCount, SolidCrafting::MaxInputs);
		for (int32 Input = 0; Input < Inputs; ++Input)
		{
			const TCHAR* ItemId = Recipe.Inputs[Input].ItemId;
			int32 Need = Recipe.Inputs[Input].Count;
			if (!ItemId || !ItemId[0] || Need <= 0)
			{
				return false;
			}
			for (int32 Slot = 0; Slot < CraftCount && Need > 0; ++Slot)
			{
				if (Loadout.Craft[Slot].IsEmpty() || Left[Slot] <= 0 || !Loadout.Craft[Slot].Is(ItemId))
				{
					continue;
				}
				const int32 Take = FMath::Min(Left[Slot], Need);
				Left[Slot] -= Take;
				Need -= Take;
			}
			if (Need > 0)
			{
				return false;
			}
		}
		for (int32 Slot = 0; Slot < CraftCount; ++Slot)
		{
			OutLeft[Slot] = Left[Slot];
		}
		return true;
	}

	/** True when the crafting slots hold enough of every input. */
	inline bool RecipeFitsCraftSlots(const FLoadout& Loadout, const FSolidRecipe& Recipe)
	{
		int32 Left[CraftCount];
		return PlanCraftConsumption(Loadout, Recipe, Left);
	}

	/** The first known recipe the crafting slots can make, or null. */
	inline const FSolidRecipe* MatchingRecipe(const FLoadout& Loadout)
	{
		for (int32 Index = 0; Index < SolidCrafting::RecipeCount; ++Index)
		{
			if (RecipeFitsCraftSlots(Loadout, SolidCrafting::Recipes[Index]))
			{
				return &SolidCrafting::Recipes[Index];
			}
		}
		return nullptr;
	}

	inline int32 FirstEmptyPackCell(const FLoadout& Loadout)
	{
		for (int32 Index = 0; Index < PackCount; ++Index)
		{
			if (Loadout.Pack[Index].IsEmpty())
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** True when a known recipe fits the crafting slots and the pack has an empty cell. */
	inline bool CraftButtonEnabled(const FLoadout& Loadout)
	{
		return FirstEmptyPackCell(Loadout) != INDEX_NONE && MatchingRecipe(Loadout) != nullptr;
	}

	/**
	 * Press the Craft button.
	 * Each input stack shrinks by the recipe's count, and a stack that reaches zero is cleared.
	 * One crafted item goes in the first empty pack cell.
	 * False when the button is off, and the slots stay as they were.
	 */
	inline bool Craft(FLoadout& Loadout)
	{
		if (!CraftButtonEnabled(Loadout))
		{
			return false;
		}
		const FSolidRecipe* Recipe = MatchingRecipe(Loadout);
		const int32 PackCell = FirstEmptyPackCell(Loadout);
		const FSolidItemType* Output = Recipe ? SolidItemType::FindById(Recipe->OutputId) : nullptr;
		if (!Recipe || !Output || PackCell == INDEX_NONE)
		{
			return false;
		}
		int32 Left[CraftCount];
		if (!PlanCraftConsumption(Loadout, *Recipe, Left))
		{
			return false;
		}
		for (int32 Slot = 0; Slot < CraftCount; ++Slot)
		{
			if (Left[Slot] <= 0)
			{
				WriteCraft(Loadout, Slot, FSolidItem());
			}
			else if (Left[Slot] != Loadout.Craft[Slot].Count)
			{
				FSolidItem Item = Loadout.Craft[Slot];
				Item.Count = Left[Slot];
				WriteCraft(Loadout, Slot, Item);
			}
		}
		WritePack(Loadout, PackCell, FSolidItem::FromId(Output->Id, 1));
		return true;
	}

	/** True when the point is on the Craft button. Coordinates are content pixels. */
	inline bool HitCraftButton(const FPage& Page, const float X, const float Y)
	{
		if (Page.CraftButtonW <= 0.f || Page.CraftButtonH <= 0.f)
		{
			return false;
		}
		return X >= Page.CraftButtonX && Y >= Page.CraftButtonY
			&& X < Page.CraftButtonX + Page.CraftButtonW
			&& Y < Page.CraftButtonY + Page.CraftButtonH;
	}

	inline FView ContentOrigin(const float CanvasW, const float CanvasH, const FPage& Page, const float LineHeight)
	{
		float BoardW = 0.f;
		float BoardH = 0.f;
		USolidJournal::BoardSize(
			CanvasW,
			CanvasH,
			Page.ContentW,
			Page.ContentH + LineHeight + USolidJournal::LineGap,
			BoardW,
			BoardH);
		const float BoxX = (CanvasW - BoardW) * 0.5f;
		const float BoxY = (CanvasH - BoardH) * 0.5f;
		FView View;
		View.OriginX = BoxX + (BoardW - Page.ContentW) * 0.5f;
		View.OriginY = BoxY + USolidJournal::BoardPad;
		return View;
	}

	/** The first box that contains the point. Coordinates are content pixels, origin at the page. */
	inline bool HitSlot(const FPage& Page, const float X, const float Y, FSlotHit& OutHit)
	{
		OutHit = FSlotHit();
		for (const FBox& Box : Page.Boxes)
		{
			if (X < Box.X || Y < Box.Y || X >= Box.X + Box.W || Y >= Box.Y + Box.H)
			{
				continue;
			}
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
				OutHit.Index = PackIndex(Box.Column, Box.Row);
			}
			else if (Box.bCraft)
			{
				OutHit.Index = Box.Column;
			}
			else
			{
				OutHit.Index = WornIndex(Box.Slot);
			}
			return true;
		}
		return false;
	}

	/** True when both hits are the same worn box, pack cell, or chest cell. */
	inline bool SamePlace(const FSlotHit& A, const FSlotHit& B)
	{
		if (!A.bHit || !B.bHit || A.bChest != B.bChest || A.bPack != B.bPack || A.bCraft != B.bCraft)
		{
			return false;
		}
		if (A.bChest || A.bCraft)
		{
			return A.Index == B.Index;
		}
		if (A.bPack)
		{
			return A.Column == B.Column && A.Row == B.Row;
		}
		return A.Slot == B.Slot;
	}

	/** The item in a worn box, a pack cell, a chest cell, or a crafting slot. Null when the slot is empty or missing. */
	inline const FSolidItem* ItemAt(const FLoadout& Loadout, const SolidStorage::FContainer* Chest, const FSlotHit& Hit)
	{
		const FSolidItem* Slot = nullptr;
		if (!Hit.bHit)
		{
			return nullptr;
		}
		if (Hit.bChest)
		{
			if (!Chest || Hit.Index < 0 || Hit.Index >= SolidStorage::Count)
			{
				return nullptr;
			}
			Slot = &Chest->Slots[Hit.Index];
		}
		else if (Hit.bPack)
		{
			const int32 Index = PackIndex(Hit.Column, Hit.Row);
			if (Index == INDEX_NONE)
			{
				return nullptr;
			}
			Slot = &Loadout.Pack[Index];
		}
		else if (Hit.bCraft)
		{
			if (Hit.Index < 0 || Hit.Index >= CraftCount)
			{
				return nullptr;
			}
			Slot = &Loadout.Craft[Hit.Index];
		}
		else
		{
			const int32 Index = WornIndex(Hit.Slot);
			if (Index == INDEX_NONE)
			{
				return nullptr;
			}
			Slot = &Loadout.Worn[Index];
		}
		return Slot->IsEmpty() ? nullptr : Slot;
	}

	/**
	 * Put an item into a slot. An empty item clears it.
	 * The body refuses a clear, and it refuses anything that is not armour.
	 * False when the slot or the item is refused.
	 */
	inline bool PutAt(
		FLoadout& Loadout,
		SolidStorage::FContainer* Chest,
		const FSlotHit& Hit,
		const FSolidItem& Item)
	{
		if (!Hit.bHit)
		{
			return false;
		}
		if (Hit.bChest)
		{
			if (!Chest || Hit.Index < 0 || Hit.Index >= SolidStorage::Count)
			{
				return false;
			}
			SolidStorage::WriteSlot(*Chest, Hit.Index, Item);
			return true;
		}
		if (Hit.bPack)
		{
			const int32 Index = PackIndex(Hit.Column, Hit.Row);
			if (Index == INDEX_NONE)
			{
				return false;
			}
			WritePack(Loadout, Index, Item);
			return true;
		}
		if (Hit.bCraft)
		{
			if (Hit.Index < 0 || Hit.Index >= CraftCount)
			{
				return false;
			}
			WriteCraft(Loadout, Hit.Index, Item);
			return true;
		}
		const int32 Index = WornIndex(Hit.Slot);
		if (Index == INDEX_NONE)
		{
			return false;
		}
		if (Item.IsEmpty())
		{
			if (Hit.Slot == ESlot::Body)
			{
				return false;
			}
			WriteWorn(Loadout, Index, FSolidItem());
			return true;
		}
		if (!Item.Type || !WornSlotAccepts(Hit.Slot, Item.Type->Type))
		{
			return false;
		}
		WriteWorn(Loadout, Index, Item);
		return true;
	}

	/**
	 * Move an item from one slot to another.
	 * Worn boxes, pack cells, chest cells, and crafting slots all count. An occupied destination swaps when both items fit.
	 * Dragging the body armour onto an empty slot does nothing, and the body still holds armour.
	 * The same slot, an empty source, a kind that does not fit, or a chest move without a chest does nothing.
	 */
	inline bool Move(
		SolidStorage::FContainer* Chest,
		FLoadout& Loadout,
		const FSlotHit& From,
		const FSlotHit& To)
	{
		if (!From.bHit || !To.bHit || SamePlace(From, To))
		{
			return false;
		}
		if ((From.bChest || To.bChest) && !Chest)
		{
			return false;
		}
		const FSolidItem* MovingSlot = ItemAt(Loadout, Chest, From);
		if (!MovingSlot)
		{
			return false;
		}
		const FSolidItem Moving = *MovingSlot;
		const FSolidItem* DisplacedSlot = ItemAt(Loadout, Chest, To);
		const FSolidItem Displaced = DisplacedSlot ? *DisplacedSlot : FSolidItem();
		if (!PutAt(Loadout, Chest, To, Moving))
		{
			return false;
		}
		if (!PutAt(Loadout, Chest, From, Displaced))
		{
			PutAt(Loadout, Chest, To, Displaced);
			return false;
		}
		return true;
	}

	/**
	 * Move one chest cell into a worn box or a pack cell.
	 * An occupied destination swaps. A miss, an empty cell, or another chest cell does nothing.
	 */
	inline bool TakeFromChest(
		SolidStorage::FContainer& Chest,
		FLoadout& Loadout,
		const int32 ChestIndex,
		const bool bPack,
		const ESlot Slot,
		const int32 Column,
		const int32 Row)
	{
		FSlotHit From;
		From.bHit = true;
		From.bChest = true;
		From.Index = ChestIndex;
		FSlotHit To;
		To.bHit = true;
		To.bPack = bPack;
		To.Slot = Slot;
		To.Column = Column;
		To.Row = Row;
		To.Index = bPack ? PackIndex(Column, Row) : WornIndex(Slot);
		return Move(&Chest, Loadout, From, To);
	}
}

/** The inventory page. It owns whether it is open, the container, and a drag. */
class FSolidInventory : public FSolidUiPanel
{
public:
	int32 GetContainer() const;
	void SetContainer(int32 Index);
	/** Shows that storage container and refreshes the inventory. */
	void ShowContainer(int32 Index, UWorld* LiveWorld);
	/** Page Up and Page Down. One container stays. A step that lands on another container cancels a held drag. */
	void CycleContainer(int32 Delta, int32 Count);
	bool IsDragging() const;
	const SolidInventory::FSlotHit& GetDragFrom() const;
	const FString& GetDragName() const;
	bool IsCraftPressed() const;
	void SetCraftPressed(bool bPressed);

	virtual void Open() override;
	virtual void Close() override;
	virtual void AfterShow(UWorld* LiveWorld) override;
	void BeginDrag(const SolidInventory::FSlotHit& From, const FString& Name);
	void CancelDrag();
	/** Reads the loadout and the open chest, then rebuilds the page. */
	bool Refresh(UWorld* LiveWorld);
	void Press(float X, float Y, UWorld* LiveWorld);
	void Release(float X, float Y, UWorld* LiveWorld);
	/** Press, drag, and release while the inventory is open. True when the inventory is open. */
	virtual bool Poll(UWorld* LiveWorld, bool bDown) override;
	/** Page Up, Page Down, and the shoulders step the open container. */
	virtual bool HandleKey(FKey Key, UWorld* LiveWorld) override;
	/** True when the pointer ray hits a storage container. Arranging furniture leaves that click alone. That container becomes the open one. */
	virtual bool IsLaunchClick(
		float X,
		float Y,
		const FVector& Origin,
		const FVector& Direction,
		UWorld* LiveWorld) override;

	virtual bool HidesPointer() const override;

protected:
	virtual void BuildWidget() override;

private:
	void PointerAbsolute(float& X, float& Y) const;
	bool HitAt(float X, float Y, SolidInventory::FSlotHit& OutHit) const;
	FMargin DragGhostPadding() const;

	int32 Container = 0;
	bool bDragging = false;
	SolidInventory::FSlotHit DragFrom;
	FString DragName;
	bool bCraftPressed = false;
	bool bPointerWasDown = false;
	bool bChestOpen = false;
	int32 StorageCount = 0;
	FString ChestHeading;
	SolidInventory::FPage Page;
	TArray<TSharedPtr<SWidget>> SlotWidgets;
	TSharedPtr<SWidget> CraftButton;
	TSharedPtr<SWidget> PreviousMark;
	TSharedPtr<SWidget> NextMark;
};
