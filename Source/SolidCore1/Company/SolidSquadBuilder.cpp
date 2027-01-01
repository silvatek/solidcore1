#include "SolidSquadBuilder.h"
#include "SolidGameMode.h"
#include "SolidGameInstance.h"
#include "SolidGameState.h"
#include "BattlePlans/SolidBattlePlan.h"
#include "SolidCompany.h"
#include "SolidSquad.h"
#include "UI/SolidUiManager.h"
#include "UI/SolidUiLook.h"
#include "UI/SolidUiTheme.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

namespace
{
	TSharedRef<SWidget> ListFrame(const TSharedRef<SWidget>& Inner, const SolidUiTheme::FPalette& Palette)
	{
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		return SNew(SBorder)
			.BorderImage(White)
			.BorderBackgroundColor(Palette.Bronze)
			.Padding(FMargin(2.f))
			[
				SNew(SBorder)
				.BorderImage(White)
				.BorderBackgroundColor(Palette.Recess)
				.Padding(FMargin(6.f))
				[
					Inner
				]
			];
	}

	bool MatchesVocation(const ESolidVocation Vocation, const SolidSquadBuilder::EVocationFilter Filter)
	{
		switch (Filter)
		{
		case SolidSquadBuilder::EVocationFilter::All:
			return true;
		case SolidSquadBuilder::EVocationFilter::Warrior:
			return Vocation == ESolidVocation::Warrior;
		case SolidSquadBuilder::EVocationFilter::Rogue:
			return Vocation == ESolidVocation::Rogue;
		case SolidSquadBuilder::EVocationFilter::Mage:
			return Vocation == ESolidVocation::Mage;
		case SolidSquadBuilder::EVocationFilter::Cleric:
			return Vocation == ESolidVocation::Cleric;
		default:
			return false;
		}
	}

	bool MatchesFormation(
		const ESolidBattleFormation Formation,
		const SolidSquadBuilder::EFormationFilter Filter)
	{
		switch (Filter)
		{
		case SolidSquadBuilder::EFormationFilter::All:
			return true;
		case SolidSquadBuilder::EFormationFilter::Line:
			return Formation == ESolidBattleFormation::Line;
		case SolidSquadBuilder::EFormationFilter::Column:
			return Formation == ESolidBattleFormation::Column;
		case SolidSquadBuilder::EFormationFilter::Mob:
			return Formation == ESolidBattleFormation::Mob;
		case SolidSquadBuilder::EFormationFilter::Parade:
			return Formation == ESolidBattleFormation::Parade;
		default:
			return false;
		}
	}

	float ClampScroll(const float Scroll, const float ContentH, const float ViewH)
	{
		const float MaxScroll = FMath::Max(0.f, ContentH - ViewH);
		return FMath::Clamp(Scroll, 0.f, MaxScroll);
	}

	void PlaceThumb(
		const SolidSquadBuilder::FRect& Box,
		const float ContentH,
		const float Scroll,
		bool& bShow,
		SolidSquadBuilder::FRect& Thumb)
	{
		bShow = ContentH > Box.H + 0.5f;
		Thumb = SolidSquadBuilder::FRect();
		if (!bShow)
		{
			return;
		}
		const float ThumbH = FMath::Clamp(Box.H * (Box.H / ContentH), 12.f, Box.H);
		const float MaxScroll = FMath::Max(0.f, ContentH - Box.H);
		const float Travel = FMath::Max(0.f, Box.H - ThumbH);
		const float Along = MaxScroll > 0.f ? (Scroll / MaxScroll) * Travel : 0.f;
		Thumb.X = Box.X + Box.W - 8.f;
		Thumb.Y = Box.Y + Along;
		Thumb.W = 6.f;
		Thumb.H = ThumbH;
	}

	SolidSquadBuilder::FRect ChipRect(const float Left, const float Top, const int32 Index, const int32 Count)
	{
		const float Gap = 4.f;
		const float Width = Count > 0
			? (SolidSquadBuilder::ListW - Gap * static_cast<float>(Count - 1)) / static_cast<float>(Count)
			: 0.f;
		SolidSquadBuilder::FRect Chip;
		Chip.X = Left + static_cast<float>(Index) * (Width + Gap);
		Chip.Y = Top;
		Chip.W = Width;
		Chip.H = SolidSquadBuilder::ChipH;
		return Chip;
	}

	void ClipRow(
		const SolidSquadBuilder::FRect& Box,
		const float ContentY,
		const float Scroll,
		SolidSquadBuilder::FEntry& Row)
	{
		const float Top = Box.Y + ContentY - Scroll;
		const float Bottom = Top + SolidSquadBuilder::RowH;
		const float ClipTop = FMath::Max(Top, Box.Y);
		const float ClipBottom = FMath::Min(Bottom, Box.Y + Box.H);
		Row.Rect.X = Box.X + 4.f;
		Row.Rect.Y = ClipTop;
		Row.Rect.W = FMath::Max(0.f, Box.W - 16.f);
		Row.Rect.H = ClipBottom - ClipTop;
		Row.bVisible = Row.Rect.H > 0.5f && Row.Rect.W > 0.f;
	}

	bool InFirstSlots(const TArray<int32>& Slots, const int32 MaxSlots, const int32 Index)
	{
		if (Index == INDEX_NONE)
		{
			return false;
		}
		const int32 Count = FMath::Min(MaxSlots, Slots.Num());
		for (int32 Slot = 0; Slot < Count; ++Slot)
		{
			if (Slots[Slot] == Index)
			{
				return true;
			}
		}
		return false;
	}

	void FollowActivePlan(
		USolidSquad* Squad,
		const int32 ActivePlan,
		const TArray<int32>& After,
		const ESolidBattleFormation Formation,
		const ESolidBattleSpacing Spacing)
	{
		if (!Squad || ActivePlan == INDEX_NONE)
		{
			return;
		}
		const int32 Now = After.IndexOfByKey(ActivePlan);
		if (Now == INDEX_NONE)
		{
			Squad->SetHeldFormation(Formation, Spacing);
			Squad->ClearActiveBattlePlan();
			return;
		}
		Squad->SelectAssignedSlot(Now);
	}

	struct FPendingRow
	{
		int32 Index = INDEX_NONE;
		FString Label;
		float ContentY = 0.f;
	};

	void PlaceRows(
		const TArray<FPendingRow>& Pending,
		const float ContentH,
		const float RequestedScroll,
		const SolidSquadBuilder::FRect& Box,
		float& OutScroll,
		bool& bThumb,
		SolidSquadBuilder::FRect& Thumb,
		TArray<SolidSquadBuilder::FEntry>& OutRows)
	{
		OutScroll = ClampScroll(RequestedScroll, ContentH, SolidSquadBuilder::ViewH);
		PlaceThumb(Box, ContentH, OutScroll, bThumb, Thumb);
		OutRows.Reserve(Pending.Num());
		for (const FPendingRow& Item : Pending)
		{
			SolidSquadBuilder::FEntry Row;
			Row.Index = Item.Index;
			Row.Label = Item.Label;
			ClipRow(Box, Item.ContentY, OutScroll, Row);
			OutRows.Add(Row);
		}
	}
}

void SolidSquadBuilder::Layout(
	const USolidSquad* Squad,
	const int32 MaxSquadSize,
	const FView& View,
	FPage& OutPage,
	const TArray<FString>* AvailableNames)
{
	OutPage = FPage();
	const int32 MaxSquad = FMath::Max(0, MaxSquadSize);
	OutPage.MaxSquad = MaxSquad;
	OutPage.Vocation = View.Vocation;
	OutPage.Formation = View.Formation;

	const USolidCompany* Company = Squad ? Squad->GetCompany() : nullptr;
	const TArray<int32> CompanionSlots = Squad
		? Squad->GetSelectedCompanionIndices()
		: TArray<int32>();
	const TArray<int32> PlanSlots = Squad
		? Squad->GetAssignedBattlePlanIds()
		: TArray<int32>();

	int32 Filled = 0;
	const int32 Boxed = FMath::Min(MaxSquad, CompanionSlots.Num());
	for (int32 Slot = 0; Slot < Boxed; ++Slot)
	{
		if (CompanionSlots[Slot] != INDEX_NONE)
		{
			++Filled;
		}
	}
	OutPage.FilledSquad = Filled;
	OutPage.Title = FString::Printf(TEXT("Build squad  %d/%d"), Filled, MaxSquad);

	const float CompanyX = 0.f;
	const float SquadX = ListW + ColumnGap + ArrowW + ColumnGap;
	const float PlansX = SquadX + ColumnW + ColumnGap + ArrowW + ColumnGap;
	const float CompanyBoxY = HeadingH + BlockGap + ChipH + BlockGap;
	OutPage.CompanyHeading = FRect{ CompanyX, 0.f, ListW, HeadingH };
	OutPage.SquadHeading = FRect{ SquadX, 0.f, ColumnW, HeadingH };
	for (int32 Index = 0; Index < VocationFilterCount; ++Index)
	{
		OutPage.VocationChips.Add(ChipRect(
			CompanyX,
			HeadingH + BlockGap,
			Index,
			VocationFilterCount));
	}
	OutPage.CompanyBox = FRect{ CompanyX, CompanyBoxY, ListW, ViewH };
	OutPage.SquadFrame = FRect{ SquadX, HeadingH + BlockGap, ColumnW, ViewH };

	const float PlansBoxY = CompanyBoxY;
	OutPage.PlansHeading = FRect{ PlansX, 0.f, ListW, HeadingH };
	for (int32 Index = 0; Index < FormationFilterCount; ++Index)
	{
		OutPage.FormationChips.Add(ChipRect(
			PlansX,
			HeadingH + BlockGap,
			Index,
			FormationFilterCount));
	}
	OutPage.PlansBox = FRect{ PlansX, PlansBoxY, ListW, ViewH };

	{
		TArray<FPendingRow> Pending;
		if (Company)
		{
			float ContentY = 0.f;
			for (int32 Index = 0; Index < Company->GetCompanionCount(); ++Index)
			{
				if (InFirstSlots(CompanionSlots, MaxSquad, Index))
				{
					continue;
				}
				const FSolidCompanion* Companion = Company->GetCompanion(Index);
				if (!Companion || !MatchesVocation(Companion->Vocation, View.Vocation))
				{
					continue;
				}
				if (AvailableNames && !AvailableNames->Contains(Companion->Name))
				{
					continue;
				}
				FPendingRow Row;
				Row.Index = Index;
				Row.Label = SolidVocation::NameLabel(Companion->Name, Companion->Vocation);
				Row.ContentY = ContentY;
				Pending.Add(Row);
				ContentY += RowPitch;
			}
			OutPage.CompanyContentH = ContentY > 0.f ? ContentY - RowGap : 0.f;
		}
		PlaceRows(
			Pending,
			OutPage.CompanyContentH,
			View.CompanyScroll,
			OutPage.CompanyBox,
			OutPage.CompanyScroll,
			OutPage.bCompanyThumb,
			OutPage.CompanyThumb,
			OutPage.CompanyRows);
	}

	{
		TArray<FPendingRow> Pending;
		float ContentY = 0.f;
		for (int32 Slot = 0; Slot < MaxSquad; ++Slot)
		{
			FPendingRow Box;
			const int32 CompanyIndex = CompanionSlots.IsValidIndex(Slot) ? CompanionSlots[Slot] : INDEX_NONE;
			const FSolidCompanion* Companion = Company ? Company->GetCompanion(CompanyIndex) : nullptr;
			Box.Index = Companion ? CompanyIndex : INDEX_NONE;
			Box.ContentY = ContentY;
			if (Companion)
			{
				Box.Label = SolidVocation::NameLabel(Companion->Name, Companion->Vocation);
			}
			Pending.Add(Box);
			ContentY += RowPitch;
		}
		OutPage.SquadContentH = MaxSquad > 0 ? ContentY - RowGap : 0.f;
		PlaceRows(
			Pending,
			OutPage.SquadContentH,
			View.SquadScroll,
			OutPage.SquadFrame,
			OutPage.SquadScroll,
			OutPage.bSquadThumb,
			OutPage.SquadThumb,
			OutPage.SquadSlots);
	}

	{
		TArray<FPendingRow> Pending;
		if (Company)
		{
			float ContentY = 0.f;
			for (int32 Index = 0; Index < Company->GetBattlePlanCount(); ++Index)
			{
				const FSolidBattlePlan* Plan = Company->GetBattlePlan(Index);
				if (!Plan || InFirstSlots(PlanSlots, SolidBattleFormationSlots::MaxAssignedBattlePlans, Plan->Id))
				{
					continue;
				}
				if (!MatchesFormation(Plan->Formation, View.Formation))
				{
					continue;
				}
				FPendingRow Row;
				Row.Index = Plan->Id;
				Row.Label = Plan->Name;
				Row.ContentY = ContentY;
				Pending.Add(Row);
				ContentY += RowPitch;
			}
			OutPage.PlansContentH = ContentY > 0.f ? ContentY - RowGap : 0.f;
		}
		PlaceRows(
			Pending,
			OutPage.PlansContentH,
			View.PlansScroll,
			OutPage.PlansBox,
			OutPage.PlansScroll,
			OutPage.bPlansThumb,
			OutPage.PlansThumb,
			OutPage.PlanRows);
	}

	const float KeyW = (ColumnW - KeyGap) / static_cast<float>(KeyColumns);
	const float KeyH = (ViewH - KeyGap * static_cast<float>(KeyRows - 1)) / static_cast<float>(KeyRows);
	OutPage.Keys.Reserve(SolidBattleFormationSlots::MaxAssignedBattlePlans);
	for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
	{
		FEntry Key;
		const int32 PlanId = PlanSlots.IsValidIndex(Slot) ? PlanSlots[Slot] : INDEX_NONE;
		const FSolidBattlePlan* Plan = Company ? Company->GetBattlePlanById(PlanId) : nullptr;
		Key.Index = Plan ? PlanId : INDEX_NONE;
		if (Plan)
		{
			Key.Label = Plan->Name;
		}
		const int32 Column = Slot % KeyColumns;
		const int32 Row = Slot / KeyColumns;
		Key.Rect.X = SquadX + static_cast<float>(Column) * (KeyW + KeyGap);
		Key.Rect.Y = OutPage.SquadFrame.Y + ViewH + SectionGap + HeadingH + BlockGap
			+ static_cast<float>(Row) * (KeyH + KeyGap);
		Key.Rect.W = KeyW;
		Key.Rect.H = KeyH;
		Key.bVisible = true;
		OutPage.Keys.Add(Key);
	}

	float ContentW = 0.f;
	float ContentH = 0.f;
	ContentSize(ContentW, ContentH);
	OutPage.Confirm.W = ConfirmW;
	OutPage.Confirm.H = ConfirmH;
	OutPage.Confirm.X = (ContentW - ConfirmW) * 0.5f;
	OutPage.Confirm.Y = ContentH - ConfirmH;
}

SolidSquadBuilder::FHit SolidSquadBuilder::HitTest(const FPage& Page, const float X, const float Y)
{
	FHit Hit;
	for (int32 Index = 0; Index < Page.VocationChips.Num(); ++Index)
	{
		if (Page.VocationChips[Index].Contains(X, Y))
		{
			Hit.Kind = EHit::VocationFilter;
			Hit.Index = Index;
			return Hit;
		}
	}
	for (int32 Index = 0; Index < Page.FormationChips.Num(); ++Index)
	{
		if (Page.FormationChips[Index].Contains(X, Y))
		{
			Hit.Kind = EHit::FormationFilter;
			Hit.Index = Index;
			return Hit;
		}
	}
	for (const FEntry& Row : Page.CompanyRows)
	{
		if (Row.bVisible && Row.Rect.Contains(X, Y))
		{
			Hit.Kind = EHit::CompanyRow;
			Hit.Index = Row.Index;
			return Hit;
		}
	}
	if (Page.CompanyBox.Contains(X, Y))
	{
		Hit.Kind = EHit::CompanyBox;
		return Hit;
	}
	for (int32 Slot = 0; Slot < Page.SquadSlots.Num(); ++Slot)
	{
		const FEntry& Box = Page.SquadSlots[Slot];
		if (Box.bVisible && Box.Rect.Contains(X, Y))
		{
			Hit.Kind = EHit::SquadBox;
			Hit.Index = Slot;
			return Hit;
		}
	}
	for (const FEntry& Row : Page.PlanRows)
	{
		if (Row.bVisible && Row.Rect.Contains(X, Y))
		{
			Hit.Kind = EHit::PlanRow;
			Hit.Index = Row.Index;
			return Hit;
		}
	}
	if (Page.PlansBox.Contains(X, Y))
	{
		Hit.Kind = EHit::PlansBox;
		return Hit;
	}
	for (int32 Slot = 0; Slot < Page.Keys.Num(); ++Slot)
	{
		if (Page.Keys[Slot].Rect.Contains(X, Y))
		{
			Hit.Kind = EHit::KeyBox;
			Hit.Index = Slot;
			return Hit;
		}
	}
	if (Page.Confirm.Contains(X, Y))
	{
		Hit.Kind = EHit::Confirm;
	}
	return Hit;
}

bool SolidSquadBuilder::Scroll(
	const FPage& Page,
	const float X,
	const float Y,
	const float Wheel,
	FView& InOutView)
{
	if (FMath::IsNearlyZero(Wheel))
	{
		return false;
	}
	if (Page.Confirm.Contains(X, Y))
	{
		return false;
	}
	for (const FEntry& Key : Page.Keys)
	{
		if (Key.Rect.Contains(X, Y))
		{
			return false;
		}
	}

	const float Delta = -Wheel * RowPitch;
	if (Page.CompanyBox.Contains(X, Y))
	{
		InOutView.CompanyScroll = ClampScroll(
			InOutView.CompanyScroll + Delta,
			Page.CompanyContentH,
			Page.CompanyBox.H);
		return true;
	}
	if (Page.SquadFrame.Contains(X, Y))
	{
		InOutView.SquadScroll = ClampScroll(
			InOutView.SquadScroll + Delta,
			Page.SquadContentH,
			Page.SquadFrame.H);
		return true;
	}
	if (Page.PlansBox.Contains(X, Y))
	{
		InOutView.PlansScroll = ClampScroll(
			InOutView.PlansScroll + Delta,
			Page.PlansContentH,
			Page.PlansBox.H);
		return true;
	}
	return false;
}

bool SolidSquadBuilder::BeginDrag(const FPage& Page, const FHit& Hit, FDrag& OutDrag)
{
	OutDrag = FDrag();
	if (Hit.Kind == EHit::Confirm)
	{
		return false;
	}
	if (Hit.Kind == EHit::CompanyRow)
	{
		for (const FEntry& Row : Page.CompanyRows)
		{
			if (Row.Index == Hit.Index)
			{
				OutDrag.Kind = EDrag::Companion;
				OutDrag.Index = Row.Index;
				OutDrag.Label = Row.Label;
				return true;
			}
		}
		return false;
	}
	if (Hit.Kind == EHit::SquadBox && Page.SquadSlots.IsValidIndex(Hit.Index))
	{
		const FEntry& Box = Page.SquadSlots[Hit.Index];
		if (Box.Index == INDEX_NONE)
		{
			return false;
		}
		OutDrag.Kind = EDrag::Companion;
		OutDrag.Index = Box.Index;
		OutDrag.Slot = Hit.Index;
		OutDrag.Label = Box.Label;
		return true;
	}
	if (Hit.Kind == EHit::PlanRow)
	{
		for (const FEntry& Row : Page.PlanRows)
		{
			if (Row.Index == Hit.Index)
			{
				OutDrag.Kind = EDrag::Plan;
				OutDrag.Index = Row.Index;
				OutDrag.Label = Row.Label;
				return true;
			}
		}
		return false;
	}
	if (Hit.Kind == EHit::KeyBox && Page.Keys.IsValidIndex(Hit.Index))
	{
		const FEntry& Key = Page.Keys[Hit.Index];
		if (Key.Index == INDEX_NONE)
		{
			return false;
		}
		OutDrag.Kind = EDrag::Plan;
		OutDrag.Index = Key.Index;
		OutDrag.Slot = Hit.Index;
		OutDrag.Label = Key.Label;
		return true;
	}
	return false;
}

bool SolidSquadBuilder::Drop(
	USolidSquad* Squad,
	const int32 MaxSquadSize,
	const FDrag& Drag,
	const FHit& Hit)
{
	if (!Squad || !Squad->GetCompany() || Drag.Kind == EDrag::None || Hit.Kind == EHit::None
		|| Hit.Kind == EHit::Confirm)
	{
		return false;
	}

	if (Drag.Kind == EDrag::Companion)
	{
		const bool bOntoSquad = Hit.Kind == EHit::SquadBox;
		const bool bOntoCompany = Hit.Kind == EHit::CompanyBox || Hit.Kind == EHit::CompanyRow;
		if (!bOntoSquad && !bOntoCompany)
		{
			return false;
		}
		if (!Squad->GetCompany()->GetCompanion(Drag.Index))
		{
			return false;
		}

		const int32 MaxSquad = FMath::Max(0, MaxSquadSize);
		TArray<int32> Slots = Squad->GetSelectedCompanionIndices();
		if (Slots.Num() > MaxSquad)
		{
			Slots.SetNum(MaxSquad);
		}
		while (Slots.Num() < MaxSquad)
		{
			Slots.Add(INDEX_NONE);
		}
		if (MaxSquad <= 0)
		{
			return false;
		}

		if (Drag.Slot == INDEX_NONE)
		{
			if (!bOntoSquad || !Slots.IsValidIndex(Hit.Index) || Slots[Hit.Index] == Drag.Index)
			{
				return false;
			}
			Slots[Hit.Index] = Drag.Index;
		}
		else
		{
			if (!Slots.IsValidIndex(Drag.Slot))
			{
				return false;
			}
			if (bOntoCompany)
			{
				Slots[Drag.Slot] = INDEX_NONE;
			}
			else
			{
				if (!Slots.IsValidIndex(Hit.Index) || Hit.Index == Drag.Slot)
				{
					return false;
				}
				const int32 Displaced = Slots[Hit.Index];
				Slots[Hit.Index] = Slots[Drag.Slot];
				Slots[Drag.Slot] = Displaced;
			}
		}
		return Squad->SetSelectedCompanions(Slots);
	}

	const bool bOntoKey = Hit.Kind == EHit::KeyBox;
	const bool bOntoPlans = Hit.Kind == EHit::PlansBox || Hit.Kind == EHit::PlanRow;
	if (!bOntoKey && !bOntoPlans)
	{
		return false;
	}
	if (!Squad->GetCompany()->GetBattlePlanById(Drag.Index))
	{
		return false;
	}

	TArray<int32> Slots = Squad->GetAssignedBattlePlanIds();
	Slots.SetNum(SolidBattleFormationSlots::MaxAssignedBattlePlans);
	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		if (!Squad->GetCompany()->GetBattlePlanById(Slots[Slot]))
		{
			Slots[Slot] = INDEX_NONE;
		}
	}

	const int32 Active = Squad->GetActiveAssignedSlot();
	const int32 ActivePlan = Slots.IsValidIndex(Active) ? Slots[Active] : INDEX_NONE;
	const ESolidBattleFormation Formation = Squad->GetActiveFormation();
	const ESolidBattleSpacing Spacing = Squad->GetActiveSpacing();

	if (Drag.Slot == INDEX_NONE)
	{
		if (!bOntoKey || !Slots.IsValidIndex(Hit.Index) || Slots[Hit.Index] == Drag.Index)
		{
			return false;
		}
	}
	else if (!Slots.IsValidIndex(Drag.Slot))
	{
		return false;
	}
	else if (!bOntoPlans && (!Slots.IsValidIndex(Hit.Index) || Hit.Index == Drag.Slot))
	{
		return false;
	}

	const int32 Displaced = (Drag.Slot != INDEX_NONE && bOntoKey) ? Slots[Hit.Index] : INDEX_NONE;
	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		if (Slots[Slot] == Drag.Index)
		{
			Slots[Slot] = INDEX_NONE;
		}
	}
	if (bOntoKey)
	{
		Slots[Hit.Index] = Drag.Index;
		if (Drag.Slot != INDEX_NONE)
		{
			Slots[Drag.Slot] = Displaced;
		}
	}

	Squad->SetHeldFormation(Formation, Spacing);
	Squad->SetAssignedBattlePlans(Slots);
	FollowActivePlan(Squad, ActivePlan, Slots, Formation, Spacing);
	return true;
}

bool SolidSquadBuilder::HasAnythingToArrange(const USolidSquad* Squad, const int32 MaxSquadSize)
{
	const USolidCompany* Company = Squad ? Squad->GetCompany() : nullptr;
	const bool bNoCompanions = MaxSquadSize <= 0 || !Company || Company->GetCompanionCount() <= 0;
	if (!bNoCompanions)
	{
		return true;
	}
	if (!Company || Company->GetBattlePlanCount() == 0 || Company->HasOnlyDefaultBattlePlans())
	{
		return false;
	}
	return true;
}

bool SolidSquadBuilder::OpenAfterStrongholdLeave(
	FSolidSquadBuilder* SquadBuilderPanel,
	const USolidSquad* Squad,
	const int32 MaxSquadSize)
{
	if (!SquadBuilderPanel || !HasAnythingToArrange(Squad, MaxSquadSize))
	{
		return false;
	}
	SquadBuilderPanel->Open();
	return true;
}

bool FSolidSquadBuilder::IsDragging() const
{
	return bDragging;
}

const SolidSquadBuilder::FDrag& FSolidSquadBuilder::GetDrag() const
{
	return Drag;
}

void FSolidSquadBuilder::Open()
{
	FSolidUiPanel::Open();
}

void FSolidSquadBuilder::AfterShow(UWorld* LiveWorld)
{
	Refresh(LiveWorld);
}

void FSolidSquadBuilder::Close()
{
	FSolidUiPanel::Close();
	View = SolidSquadBuilder::FView();
	CancelDrag();
	Page = SolidSquadBuilder::FPage();
	Widget.Reset();
}

bool FSolidSquadBuilder::HidesPointer() const
{
	return IsDragging();
}

void FSolidSquadBuilder::BeginDrag(const SolidSquadBuilder::FDrag& Next)
{
	bDragging = true;
	Drag = Next;
}

void FSolidSquadBuilder::CancelDrag()
{
	bDragging = false;
	Drag = SolidSquadBuilder::FDrag();
}

FMargin FSolidSquadBuilder::DragGhostPadding() const
{
	if (!Widget.IsValid() || !FSlateApplication::IsInitialized())
	{
		return FMargin(0.f);
	}
	const FVector2D Local = Widget->GetCachedGeometry().AbsoluteToLocal(
		FSlateApplication::Get().GetCursorPos());
	return FMargin(Local.X, Local.Y, 0.f, 0.f);
}

void FSolidSquadBuilder::PointerAbsolute(float& X, float& Y) const
{
	if (FSlateApplication::IsInitialized())
	{
		const FVector2D Cursor = FSlateApplication::Get().GetCursorPos();
		X = Cursor.X;
		Y = Cursor.Y;
	}
}

SolidSquadBuilder::FHit FSolidSquadBuilder::HitAt(const float X, const float Y) const
{
	SolidSquadBuilder::FHit Hit;
	for (int32 Index = 0; Index < VocationWidgets.Num(); ++Index)
	{
		if (SolidUiLook::Contains(VocationWidgets[Index], X, Y))
		{
			Hit.Kind = SolidSquadBuilder::EHit::VocationFilter;
			Hit.Index = Index;
			return Hit;
		}
	}
	for (int32 Index = 0; Index < FormationWidgets.Num(); ++Index)
	{
		if (SolidUiLook::Contains(FormationWidgets[Index], X, Y))
		{
			Hit.Kind = SolidSquadBuilder::EHit::FormationFilter;
			Hit.Index = Index;
			return Hit;
		}
	}
	int32 CompanyWidget = 0;
	for (const SolidSquadBuilder::FEntry& Row : Page.CompanyRows)
	{
		if (!Row.bVisible)
		{
			continue;
		}
		if (CompanyWidgets.IsValidIndex(CompanyWidget) && SolidUiLook::Contains(CompanyWidgets[CompanyWidget], X, Y))
		{
			Hit.Kind = SolidSquadBuilder::EHit::CompanyRow;
			Hit.Index = Row.Index;
			return Hit;
		}
		++CompanyWidget;
	}
	if (SolidUiLook::Contains(CompanyBoxWidget, X, Y))
	{
		Hit.Kind = SolidSquadBuilder::EHit::CompanyBox;
		return Hit;
	}
	int32 SquadWidget = 0;
	for (int32 Slot = 0; Slot < Page.SquadSlots.Num(); ++Slot)
	{
		if (!Page.SquadSlots[Slot].bVisible)
		{
			continue;
		}
		if (SquadWidgets.IsValidIndex(SquadWidget) && SolidUiLook::Contains(SquadWidgets[SquadWidget], X, Y))
		{
			Hit.Kind = SolidSquadBuilder::EHit::SquadBox;
			Hit.Index = Slot;
			return Hit;
		}
		++SquadWidget;
	}
	int32 PlanWidget = 0;
	for (const SolidSquadBuilder::FEntry& Row : Page.PlanRows)
	{
		if (!Row.bVisible)
		{
			continue;
		}
		if (PlanWidgets.IsValidIndex(PlanWidget) && SolidUiLook::Contains(PlanWidgets[PlanWidget], X, Y))
		{
			Hit.Kind = SolidSquadBuilder::EHit::PlanRow;
			Hit.Index = Row.Index;
			return Hit;
		}
		++PlanWidget;
	}
	if (SolidUiLook::Contains(PlansBoxWidget, X, Y))
	{
		Hit.Kind = SolidSquadBuilder::EHit::PlansBox;
		return Hit;
	}
	for (int32 Slot = 0; Slot < KeyWidgets.Num(); ++Slot)
	{
		if (SolidUiLook::Contains(KeyWidgets[Slot], X, Y))
		{
			Hit.Kind = SolidSquadBuilder::EHit::KeyBox;
			Hit.Index = Slot;
			return Hit;
		}
	}
	if (SolidUiLook::Contains(ConfirmWidget, X, Y))
	{
		Hit.Kind = SolidSquadBuilder::EHit::Confirm;
	}
	return Hit;
}

bool FSolidSquadBuilder::Refresh(UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}

	const USolidSquad* Squad = nullptr;
	int32 MaxSquadSize = 0;
	const TArray<FString>* AvailableNames = nullptr;
	if (LiveWorld)
	{
		if (const ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			Squad = GameMode->GetSquad();
			MaxSquadSize = GameMode->GetMaxSquadSize();
			if (const USolidGameState* State = GameMode->GetConfiguration())
			{
				if (State->bAvailableCompanionsFromProxy)
				{
					AvailableNames = &State->AvailableCompanions;
				}
			}
		}
	}

	SolidSquadBuilder::FPage Next;
	SolidSquadBuilder::Layout(Squad, MaxSquadSize, View, Next, AvailableNames);
	View.CompanyScroll = Next.CompanyScroll;
	View.PlansScroll = Next.PlansScroll;
	View.SquadScroll = Next.SquadScroll;
	if (Widget.IsValid()
		&& Next.Title == Page.Title
		&& Next.Vocation == Page.Vocation
		&& Next.Formation == Page.Formation
		&& Next.CompanyRows.Num() == Page.CompanyRows.Num()
		&& Next.SquadSlots.Num() == Page.SquadSlots.Num()
		&& Next.PlanRows.Num() == Page.PlanRows.Num()
		&& Next.Keys.Num() == Page.Keys.Num())
	{
		bool bSame = true;
		for (int32 Index = 0; bSame && Index < Next.CompanyRows.Num(); ++Index)
		{
			bSame = Next.CompanyRows[Index].Label == Page.CompanyRows[Index].Label
				&& Next.CompanyRows[Index].bVisible == Page.CompanyRows[Index].bVisible;
		}
		for (int32 Index = 0; bSame && Index < Next.SquadSlots.Num(); ++Index)
		{
			bSame = Next.SquadSlots[Index].Label == Page.SquadSlots[Index].Label;
		}
		for (int32 Index = 0; bSame && Index < Next.PlanRows.Num(); ++Index)
		{
			bSame = Next.PlanRows[Index].Label == Page.PlanRows[Index].Label
				&& Next.PlanRows[Index].bVisible == Page.PlanRows[Index].bVisible;
		}
		for (int32 Index = 0; bSame && Index < Next.Keys.Num(); ++Index)
		{
			bSame = Next.Keys[Index].Label == Page.Keys[Index].Label;
		}
		if (bSame
			&& bShownDragging == bDragging
			&& ShownDragLabel == Drag.Label)
		{
			Page = Next;
			return false;
		}
	}

	Page = Next;
	Widget.Reset();
	BuildWidget();
	return true;
}

void FSolidSquadBuilder::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateFontInfo Font = SolidUiLook::Font();
	VocationWidgets.Reset();
	FormationWidgets.Reset();
	CompanyWidgets.Reset();
	SquadWidgets.Reset();
	PlanWidgets.Reset();
	KeyWidgets.Reset();

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Body->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 12.f))
		[
			SolidUiLook::Line(Page.Title.IsEmpty() ? FString(TEXT("Build squad")) : Page.Title, Palette.Title, SolidUiLook::TitleFont())
		];

	TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	TSharedRef<SVerticalBox> Company = SNew(SVerticalBox);
	Company->AddSlot().AutoHeight()[SolidUiLook::Line(TEXT("Company"), Palette.Title, Font)];
	TSharedRef<SHorizontalBox> Vocation = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < SolidSquadBuilder::VocationFilterCount; ++Index)
	{
		const bool bSelected = static_cast<int32>(Page.Vocation) == Index;
		TSharedRef<SWidget> Chip = bSelected
			? SolidUiLook::SelectedLine(SolidSquadBuilder::VocationFilterName(static_cast<SolidSquadBuilder::EVocationFilter>(Index)))
			: SolidUiLook::UnselectedLine(SolidSquadBuilder::VocationFilterName(static_cast<SolidSquadBuilder::EVocationFilter>(Index)), Palette.Ink);
		VocationWidgets.Add(Chip);
		Vocation->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 6.f, 0.f))[Chip];
	}
	Company->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f))[Vocation];
	TSharedRef<SVerticalBox> CompanyRows = SNew(SVerticalBox);
	for (const SolidSquadBuilder::FEntry& Row : Page.CompanyRows)
	{
		if (!Row.bVisible)
		{
			continue;
		}
		TSharedRef<SWidget> Line = SolidUiLook::UnselectedLine(Row.Label, Palette.Ink);
		CompanyWidgets.Add(Line);
		CompanyRows->AddSlot().AutoHeight()[Line];
	}
	CompanyBoxWidget = SNew(SBox)
		.MinDesiredWidth(SolidSquadBuilder::ListW)
		.MinDesiredHeight(SolidSquadBuilder::ViewH)
		[CompanyRows];
	Company->AddSlot().AutoHeight()[CompanyBoxWidget.ToSharedRef()];

	TSharedRef<SVerticalBox> Squad = SNew(SVerticalBox);
	Squad->AddSlot().AutoHeight()[SolidUiLook::Line(TEXT("Squad"), Palette.Title, Font)];
	TSharedRef<SVerticalBox> SquadRows = SNew(SVerticalBox);
	for (const SolidSquadBuilder::FEntry& Box : Page.SquadSlots)
	{
		if (!Box.bVisible)
		{
			continue;
		}
		TSharedRef<SWidget> Line = SolidUiLook::UnselectedLine(Box.Label.IsEmpty() ? FString(TEXT(" ")) : Box.Label, Palette.Ink);
		SquadWidgets.Add(Line);
		SquadRows->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 4.f))[Line];
	}
	SquadFrameWidget = SNew(SBox)
		.MinDesiredWidth(SolidSquadBuilder::ColumnW)
		.MinDesiredHeight(SolidSquadBuilder::ViewH)
		[SquadRows];
	Squad->AddSlot().AutoHeight()[SquadFrameWidget.ToSharedRef()];

	TSharedRef<SVerticalBox> Plans = SNew(SVerticalBox);
	Plans->AddSlot().AutoHeight()[SolidUiLook::Line(TEXT("Battle plans"), Palette.Title, Font)];
	TSharedRef<SHorizontalBox> Formation = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < SolidSquadBuilder::FormationFilterCount; ++Index)
	{
		const bool bSelected = static_cast<int32>(Page.Formation) == Index;
		TSharedRef<SWidget> Chip = bSelected
			? SolidUiLook::SelectedLine(SolidSquadBuilder::FormationFilterName(static_cast<SolidSquadBuilder::EFormationFilter>(Index)))
			: SolidUiLook::UnselectedLine(SolidSquadBuilder::FormationFilterName(static_cast<SolidSquadBuilder::EFormationFilter>(Index)), Palette.Ink);
		FormationWidgets.Add(Chip);
		Formation->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 6.f, 0.f))[Chip];
	}
	Plans->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f))[Formation];
	TSharedRef<SVerticalBox> PlanRows = SNew(SVerticalBox);
	for (const SolidSquadBuilder::FEntry& Row : Page.PlanRows)
	{
		if (!Row.bVisible)
		{
			continue;
		}
		TSharedRef<SWidget> Line = SolidUiLook::UnselectedLine(Row.Label, Palette.Ink);
		PlanWidgets.Add(Line);
		PlanRows->AddSlot().AutoHeight()[Line];
	}
	PlansBoxWidget = SNew(SBox)
		.MinDesiredWidth(SolidSquadBuilder::ListW)
		.MinDesiredHeight(SolidSquadBuilder::ViewH)
		[PlanRows];
	Plans->AddSlot().AutoHeight()[PlansBoxWidget.ToSharedRef()];

	TSharedRef<SVerticalBox> Available = SNew(SVerticalBox);
	Available->AddSlot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 4.f))
		[SolidUiLook::Line(TEXT("Available plans"), Palette.Title, Font)];
	TSharedRef<SVerticalBox> KeyRows = SNew(SVerticalBox);
	for (int32 Row = 0; Row < SolidSquadBuilder::KeyRows; ++Row)
	{
		TSharedRef<SHorizontalBox> KeyLine = SNew(SHorizontalBox);
		for (int32 Column = 0; Column < SolidSquadBuilder::KeyColumns; ++Column)
		{
			const int32 Slot = Row * SolidSquadBuilder::KeyColumns + Column;
			if (!Page.Keys.IsValidIndex(Slot))
			{
				continue;
			}
			const SolidSquadBuilder::FEntry& Key = Page.Keys[Slot];
			const FString Text = Key.Label.IsEmpty()
				? FString::Printf(TEXT("F%d"), Slot + 1)
				: FString::Printf(TEXT("F%d  %s"), Slot + 1, *Key.Label);
			TSharedRef<SWidget> Line = SolidUiLook::UnselectedLine(Text, Palette.Ink);
			KeyWidgets.Add(Line);
			KeyLine->AddSlot().FillWidth(1.f).Padding(FMargin(0.f, 0.f, Column == 0 ? 4.f : 0.f, 4.f))[Line];
		}
		KeyRows->AddSlot().AutoHeight()[KeyLine];
	}
	Available->AddSlot().AutoHeight()
		[SNew(SBox).MinDesiredWidth(SolidSquadBuilder::ColumnW).MinDesiredHeight(SolidSquadBuilder::ViewH)[KeyRows]];
	Squad->AddSlot().AutoHeight()[Available];

	TSharedRef<SVerticalBox> LeftArrow = SNew(SVerticalBox);
	LeftArrow->AddSlot().AutoHeight().Padding(FMargin(0.f, SolidSquadBuilder::CompanyListTop, 0.f, 0.f))
		[
			SNew(SBox)
			.MinDesiredWidth(SolidSquadBuilder::ArrowW)
			.MinDesiredHeight(SolidSquadBuilder::ViewH)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SolidUiLook::Line(TEXT("▶"), Palette.Title, FCoreStyle::GetDefaultFontStyle("Regular", 28))
			]
		];
	TSharedRef<SVerticalBox> RightArrow = SNew(SVerticalBox);
	RightArrow->AddSlot().AutoHeight().Padding(FMargin(0.f, SolidSquadBuilder::KeysTop, 0.f, 0.f))
		[
			SNew(SBox)
			.MinDesiredWidth(SolidSquadBuilder::ArrowW)
			.MinDesiredHeight(SolidSquadBuilder::ViewH)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SolidUiLook::Line(TEXT("◀"), Palette.Title, FCoreStyle::GetDefaultFontStyle("Regular", 28))
			]
		];

	Columns->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, SolidSquadBuilder::ColumnGap, 0.f))[ListFrame(Company, Palette)];
	Columns->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, SolidSquadBuilder::ColumnGap, 0.f))[LeftArrow];
	Columns->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, SolidSquadBuilder::ColumnGap, 0.f))[ListFrame(Squad, Palette)];
	Columns->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, SolidSquadBuilder::ColumnGap, 0.f))[RightArrow];
	Columns->AddSlot().AutoWidth()[ListFrame(Plans, Palette)];
	Body->AddSlot().AutoHeight()[Columns];

	bShownDragging = IsDragging();
	ShownDragLabel = Drag.Label;

	ConfirmWidget = SolidUiLook::UnselectedButton(
		SolidSquadBuilder::ConfirmLabel,
		FOnClicked::CreateLambda([this]()
		{
			return FReply::Handled();
		}));
	Body->AddSlot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(FMargin(0.f, 12.f, 0.f, 0.f))
		[ConfirmWidget.ToSharedRef()];

	TSharedRef<SWidget> Panel = SolidUiLook::MenuPanel(Body);
	if (bShownDragging && !ShownDragLabel.IsEmpty())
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
					SolidUiLook::SelectedLine(ShownDragLabel)
				]
			];
	}
	else
	{
		Widget = Panel;
	}
}

void FSolidSquadBuilder::Press(float X, float Y, UWorld* LiveWorld)
{
	PointerAbsolute(X, Y);
	const SolidSquadBuilder::FHit Hit = HitAt(X, Y);
	if (Hit.Kind == SolidSquadBuilder::EHit::VocationFilter
		&& Hit.Index >= 0
		&& Hit.Index < SolidSquadBuilder::VocationFilterCount)
	{
		SolidSquadBuilder::ChooseVocation(View, static_cast<SolidSquadBuilder::EVocationFilter>(Hit.Index));
		Refresh(LiveWorld);
		return;
	}
	if (Hit.Kind == SolidSquadBuilder::EHit::FormationFilter
		&& Hit.Index >= 0
		&& Hit.Index < SolidSquadBuilder::FormationFilterCount)
	{
		SolidSquadBuilder::ChooseFormation(View, static_cast<SolidSquadBuilder::EFormationFilter>(Hit.Index));
		Refresh(LiveWorld);
		return;
	}
	if (Hit.Kind == SolidSquadBuilder::EHit::Confirm)
	{
		return;
	}
	SolidSquadBuilder::FDrag Next;
	if (!SolidSquadBuilder::BeginDrag(Page, Hit, Next))
	{
		return;
	}
	BeginDrag(Next);
	Refresh(LiveWorld);
}

bool FSolidSquadBuilder::SelectAt(float X, float Y)
{
	PointerAbsolute(X, Y);
	return HitAt(X, Y).Kind == SolidSquadBuilder::EHit::Confirm;
}

void FSolidSquadBuilder::Release(float X, float Y, UWorld* LiveWorld)
{
	if (!IsDragging())
	{
		return;
	}
	PointerAbsolute(X, Y);
	const SolidSquadBuilder::FDrag Held = Drag;
	CancelDrag();
	const SolidSquadBuilder::FHit Hit = HitAt(X, Y);
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	if (SolidSquadBuilder::Drop(GameMode->GetSquad(), GameMode->GetMaxSquadSize(), Held, Hit)
		&& Held.Kind == SolidSquadBuilder::EDrag::Companion)
	{
		GameMode->RefreshFieldedSquad();
	}
	Refresh(LiveWorld);
}

bool FSolidSquadBuilder::Poll(UWorld* LiveWorld, const bool bDown)
{
	if (!IsOpen())
	{
		CancelDrag();
		bPointerWasDown = bDown;
		return false;
	}

	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	FSolidMouseInfo Mouse;
	const bool bHasPoint = GameMode && GameMode->GetUiManager().QueryMouse(Mouse, false);
	if (bDown && !bPointerWasDown && bHasPoint)
	{
		if (GameMode->GetUiManager().SelectAt(Mouse.X, Mouse.Y))
		{
			GameMode->GetUiManager().Confirm();
		}
		else
		{
			Press(Mouse.X, Mouse.Y, LiveWorld);
		}
	}
	else if (!bDown && bPointerWasDown)
	{
		if (bHasPoint)
		{
			Release(Mouse.X, Mouse.Y, LiveWorld);
		}
		else
		{
			CancelDrag();
		}
	}
	bPointerWasDown = bDown;
	return true;
}

void FSolidSquadBuilder::Scroll(float X, float Y, const float Wheel)
{
	PointerAbsolute(X, Y);
	if (SolidUiLook::Contains(CompanyBoxWidget, X, Y))
	{
		View.CompanyScroll -= Wheel * SolidSquadBuilder::RowPitch;
	}
	else if (SolidUiLook::Contains(SquadFrameWidget, X, Y))
	{
		View.SquadScroll -= Wheel * SolidSquadBuilder::RowPitch;
	}
	else if (SolidUiLook::Contains(PlansBoxWidget, X, Y))
	{
		View.PlansScroll -= Wheel * SolidSquadBuilder::RowPitch;
	}
}

FSolidPanelResult FSolidSquadBuilder::Confirm(UWorld* LiveWorld)
{
	FSolidPanelResult Result;
	if (!IsOpen())
	{
		return Result;
	}
	if (ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr)
	{
		if (GameMode->IsStrongholdLeavePending())
		{
			GameMode->CompleteStrongholdLeave();
			Result.bHideSelf = true;
			return Result;
		}
		GameMode->RefreshFieldedSquad();
	}
	Result.bHideSelf = true;
	return Result;
}
