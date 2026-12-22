#include "SolidUiPanel.h"

#include "HUD/SolidPointer.h"
#include "SolidGameMode.h"
#include "UI/SolidUiManager.h"
#include "UI/SolidUiTheme.h"
#include "SolidUiLook.h"
#include "Engine/World.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	bool FindLabel(const SWidget& Widget, FString& OutLabel)
	{
		if (Widget.GetType() == TEXT("STextBlock"))
		{
			OutLabel = static_cast<const STextBlock&>(Widget).GetText().ToString();
			return true;
		}
		FChildren* Children = const_cast<SWidget&>(Widget).GetChildren();
		if (!Children)
		{
			return false;
		}
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (FindLabel(Children->GetChildAt(Index).Get(), OutLabel))
			{
				return true;
			}
		}
		return false;
	}

	TSharedPtr<SWidget> FindButton(const TSharedPtr<SWidget>& Widget, const FString& Text)
	{
		if (!Widget.IsValid())
		{
			return nullptr;
		}
		if (Widget->GetType() == TEXT("SButton"))
		{
			FString Label;
			if (FindLabel(*Widget, Label) && Label == Text)
			{
				return Widget;
			}
		}
		FChildren* Children = Widget->GetChildren();
		if (!Children)
		{
			return nullptr;
		}
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (TSharedPtr<SWidget> Found = FindButton(Children->GetChildAt(Index), Text))
			{
				return Found;
			}
		}
		return nullptr;
	}
}

bool FSolidUiPanel::IsOpen() const
{
	return bOpen;
}

void FSolidUiPanel::Open()
{
	bOpen = true;
}

void FSolidUiPanel::Close()
{
	bOpen = false;
	bHoverSampled = false;
}

void FSolidUiPanel::AfterShow(UWorld* LiveWorld)
{
	(void)LiveWorld;
}

bool FSolidUiPanel::IsOverlay() const
{
	return true;
}

bool FSolidUiPanel::HidesPointer() const
{
	return false;
}

bool FSolidUiPanel::HidesHud() const
{
	return false;
}

bool FSolidUiPanel::FreezesCamera() const
{
	return false;
}

TSharedPtr<SWidget> FSolidUiPanel::GetWidget()
{
	if (!Widget.IsValid())
	{
		BuildWidget();
	}
	return Widget;
}

int32 FSolidUiPanel::GetIndex() const
{
	return RowIndex;
}

void FSolidUiPanel::Move(const int32 Delta)
{
	const int32 Count = GetRowCount();
	if (Count <= 0)
	{
		RowIndex = 0;
		return;
	}
	int32 Wrapped = (RowIndex + Delta) % Count;
	if (Wrapped < 0)
	{
		Wrapped += Count;
	}
	RowIndex = Wrapped;
	RefreshRows();
}

void FSolidUiPanel::MoveGroup(const int32)
{
}

void FSolidUiPanel::SetIndex(const int32 NewIndex)
{
	const int32 Count = GetRowCount();
	if (Count <= 0)
	{
		RowIndex = 0;
		return;
	}
	RowIndex = FMath::Clamp(NewIndex, 0, Count - 1);
	RefreshRows();
}

bool FSolidUiPanel::TakeChosenRow()
{
	const bool bChosen = bRowChosen;
	bRowChosen = false;
	return bChosen;
}

bool FSolidUiPanel::RowAbsoluteCenter(const int32 Row, FVector2D& OutCenter) const
{
	if (!RowWidgets.IsValidIndex(Row) || !RowWidgets[Row].IsValid())
	{
		return false;
	}
	const FGeometry& Geometry = RowWidgets[Row]->GetCachedGeometry();
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X <= 0.f || Size.Y <= 0.f)
	{
		return false;
	}
	OutCenter = Geometry.LocalToAbsolute(Size * 0.5f);
	return true;
}

bool FSolidUiPanel::SelectAt(const float X, const float Y)
{
	for (int32 Row = 0; Row < RowWidgets.Num(); ++Row)
	{
		if (SolidUiLook::Contains(RowWidgets[Row], X, Y))
		{
			SetIndex(Row);
			return true;
		}
	}
	return false;
}

bool FSolidUiPanel::ChooseCurrent()
{
	if (RowIndex < 0 || RowIndex >= GetRowCount() || !CanOpenRow(RowIndex))
	{
		return false;
	}
	bRowChosen = true;
	return true;
}

void FSolidUiPanel::BuildTitledList(const FString& Title)
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	Rows = SNew(SVerticalBox);
	bKeepsTitle = true;
	Rows->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SolidUiLook::Line(Title, Palette.Title, SolidUiLook::TitleFont())
		];
	RefreshRows();
	Widget = SolidUiLook::MenuPanel(Rows.ToSharedRef());
}

void FSolidUiPanel::BuildList()
{
	Rows = SNew(SVerticalBox);
	bKeepsTitle = false;
	RefreshRows();
	Widget = Rows;
}

void FSolidUiPanel::RefreshRows()
{
	if (!Rows.IsValid())
	{
		return;
	}
	const int32 Keep = bKeepsTitle ? 1 : 0;
	while (Rows->NumSlots() > Keep)
	{
		Rows->RemoveSlot(Rows->GetSlot(Keep).GetWidget());
	}
	RowWidgets.Reset();

	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const int32 Count = GetRowCount();
	for (int32 Row = 0; Row < Count; ++Row)
	{
		const FString Label = FString::Printf(TEXT("%d %s"), Row + 1, *GetRowLabel(Row));
		const bool bCanOpen = CanOpenRow(Row);
		TSharedPtr<SWidget> RowWidget;
		if (bCanOpen && Row == RowIndex)
		{
			RowWidget = SolidUiLook::SelectedLine(Label);
		}
		else
		{
			RowWidget = SolidUiLook::UnselectedLine(Label, bCanOpen ? Palette.Ink : Palette.Hint);
		}
		RowWidgets.Add(RowWidget);
		Rows->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, 0.f, 0.f, 4.f))
			[
				RowWidget.ToSharedRef()
			];
	}
}

int32 FSolidUiPanel::GetRowCount() const
{
	return 0;
}

FString FSolidUiPanel::GetRowLabel(const int32 Row) const
{
	return FString();
}

bool FSolidUiPanel::CanOpenRow(const int32 Row) const
{
	return true;
}

bool FSolidUiPanel::CloseContains(const float X, const float Y) const
{
	return SolidUiLook::Contains(CloseButton, X, Y);
}

bool FSolidUiPanel::ClickButton(const FString& Text)
{
	const TSharedPtr<SWidget> Button = FindButton(GetWidget(), Text);
	if (!Button.IsValid())
	{
		return false;
	}
	StaticCastSharedPtr<SButton>(Button)->SimulateClick();
	return true;
}

void FSolidUiPanel::SelectNumberedOption(int32 Index)
{
	(void)Index;
}

FSolidPanelResult FSolidUiPanel::Confirm(UWorld* LiveWorld)
{
	(void)LiveWorld;
	return FSolidPanelResult();
}

bool FSolidUiPanel::HandlesOverlayClick() const
{
	return false;
}

bool FSolidUiPanel::TakePendingConfirmClick()
{
	return false;
}

bool FSolidUiPanel::ConfirmAfterSelect()
{
	return false;
}

bool FSolidUiPanel::HandleKey(FKey Key, UWorld* LiveWorld)
{
	(void)Key;
	(void)LiveWorld;
	return false;
}

bool FSolidUiPanel::Refresh(UWorld* LiveWorld)
{
	(void)LiveWorld;
	return false;
}

bool FSolidUiPanel::Poll(UWorld* LiveWorld, const bool bDown)
{
	(void)LiveWorld;
	(void)bDown;
	return false;
}

bool FSolidMouseInfo::IsCameraPanning() const
{
	return SolidPointer::AllowsMouseLook(bRightDown);
}

bool FSolidUiPanel::Hover(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return false;
	}
	FSolidMouseInfo Mouse;
	if (!GameMode->GetUiManager().QueryMouse(Mouse, false))
	{
		return false;
	}
	const FVector2D Position(Mouse.X, Mouse.Y);
	if (bHoverSampled && Position.Equals(HoverSample, 0.5f))
	{
		return false;
	}
	bHoverSampled = true;
	HoverSample = Position;
	return GameMode->GetUiManager().SelectAt(Mouse.X, Mouse.Y);
}

bool FSolidUiPanel::IsLaunchClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	(void)Mouse;
	(void)LiveWorld;
	return false;
}

bool FSolidUiPanel::HandleWorldClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	(void)Mouse;
	(void)LiveWorld;
	return false;
}

bool FSolidUiPanel::SelectOptionWithText(const FString& Text)
{
	const int32 Count = GetRowCount();
	for (int32 Row = 0; Row < Count; ++Row)
	{
		const FString Label = GetRowLabel(Row);
		const FString Numbered = FString::Printf(TEXT("%d %s"), Row + 1, *Label);
		if (Label == Text || Numbered == Text)
		{
			SetIndex(Row);
			return true;
		}
	}
	return ClickButton(Text);
}

void FSolidUiPanel::SetCloseHandler(TFunction<void()> Handler)
{
	CloseHandler = MoveTemp(Handler);
}

void FSolidUiPanel::SetNumberHandler(TFunction<void()> Handler)
{
	NumberHandler = MoveTemp(Handler);
}

void FSolidUiPanel::BuildWidget()
{
}

void FSolidUiPanel::RequestClose()
{
	if (CloseHandler)
	{
		CloseHandler();
	}
}

void FSolidUiPanel::RequestNumber()
{
	if (NumberHandler)
	{
		NumberHandler();
	}
}
