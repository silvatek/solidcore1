#include "SolidCompanySelect.h"

#include "Engine/World.h"
#include "UI/SolidUiManager.h"
#include "UI/SolidUiTheme.h"
#include "UI/SolidUiLook.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

const TCHAR* FSolidCompanySelect::Label(const ESolidCompanySelectButton Which)
{
	switch (Which)
	{
	case ESolidCompanySelectButton::Ok: return OkLabel;
	case ESolidCompanySelectButton::Quit: return QuitLabel;
	default: return NewLabel;
	}
}

int32 FSolidCompanySelect::GetCount() const
{
	return Count;
}

int32 FSolidCompanySelect::GetIndex() const
{
	return Index;
}

ESolidCompanySelectButton FSolidCompanySelect::GetButton() const
{
	return Button;
}

bool FSolidCompanySelect::IsListFocused() const
{
	return Group == EGroup::List;
}

bool FSolidCompanySelect::IsButtonFocused() const
{
	return Group == EGroup::Button;
}

bool FSolidCompanySelect::HasCompany() const
{
	return Index >= 0 && Index < Count;
}

bool FSolidCompanySelect::IsOkLit() const
{
	if (Group == EGroup::Button)
	{
		return Button == ESolidCompanySelectButton::Ok && HasCompany();
	}
	return HasCompany();
}

bool FSolidCompanySelect::IsNewLit() const
{
	if (Group == EGroup::Button)
	{
		return Button == ESolidCompanySelectButton::New;
	}
	return !HasCompany();
}

bool FSolidCompanySelect::IsQuitLit() const
{
	return Group == EGroup::Button && Button == ESolidCompanySelectButton::Quit;
}

void FSolidCompanySelect::SetRows(const TArray<FSolidCompanyListRow>& Next)
{
	Rows = Next;
	SetCount(Rows.Num());
}

void FSolidCompanySelect::CollectRows(UWorld* LiveWorld, TArray<FSolidCompanyListRow>& OutRows)
{
	OutRows.Reset();
	if (!LiveWorld)
	{
		return;
	}
	if (USolidGameInstance* Game = LiveWorld->GetGameInstance<USolidGameInstance>())
	{
		const int32 Count = Game->CompanyChoiceCount();
		for (int32 Row = 0; Row < Count; ++Row)
		{
			OutRows.Add(Game->CompanyChoiceRow(Row));
		}
	}
}

void FSolidCompanySelect::LoadRows(UWorld* LiveWorld)
{
	TArray<FSolidCompanyListRow> Collected;
	CollectRows(LiveWorld, Collected);
	SetRows(Collected);
}

bool FSolidCompanySelect::Refresh(UWorld* LiveWorld)
{
	return RefreshRows(LiveWorld);
}

bool FSolidCompanySelect::RefreshRows(UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}

	TArray<FSolidCompanyListRow> Collected;
	CollectRows(LiveWorld, Collected);
	if (Collected.Num() == Rows.Num())
	{
		bool bSame = true;
		for (int32 Row = 0; Row < Collected.Num(); ++Row)
		{
			if (Collected[Row].CompanyName != Rows[Row].CompanyName
				|| Collected[Row].PlayerTitle != Rows[Row].PlayerTitle
				|| Collected[Row].CaptainLocation != Rows[Row].CaptainLocation
				|| Collected[Row].Modified != Rows[Row].Modified)
			{
				bSame = false;
				break;
			}
		}
		if (bSame)
		{
			return false;
		}
	}

	SetRows(Collected);
	return true;
}

void FSolidCompanySelect::SetCount(const int32 NewCount)
{
	Count = FMath::Max(NewCount, 0);
	if (!HasCompany())
	{
		Index = INDEX_NONE;
		if (Group == EGroup::Button && Button == ESolidCompanySelectButton::Ok)
		{
			Button = ESolidCompanySelectButton::New;
		}
	}
	RefreshPage();
}

void FSolidCompanySelect::Move(const int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}
	if (Group == EGroup::Button)
	{
		int32 Next = static_cast<int32>(Button) + Delta;
		const int32 Span = ButtonCount;
		Next %= Span;
		if (Next < 0)
		{
			Next += Span;
		}
		Button = static_cast<ESolidCompanySelectButton>(Next);
		if (Button == ESolidCompanySelectButton::Ok && !HasCompany())
		{
			Button = Delta > 0 ? ESolidCompanySelectButton::New : ESolidCompanySelectButton::Quit;
		}
		RefreshPage();
		return;
	}
	if (Count <= 0)
	{
		return;
	}
	if (!HasCompany())
	{
		Index = Delta < 0 ? Count - 1 : 0;
		RefreshPage();
		return;
	}
	int32 Next = Index + Delta;
	Next %= Count;
	if (Next < 0)
	{
		Next += Count;
	}
	Index = Next;
	RefreshPage();
}

void FSolidCompanySelect::EnterButtons()
{
	Group = EGroup::Button;
	Button = HasCompany() ? ESolidCompanySelectButton::Ok : ESolidCompanySelectButton::New;
}

void FSolidCompanySelect::MoveGroup(const int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}
	if (Group == EGroup::List)
	{
		EnterButtons();
		RefreshPage();
		return;
	}
	Group = EGroup::List;
	RefreshPage();
}

void FSolidCompanySelect::SelectNumber(const int32 Ordinal)
{
	SelectCompany(Ordinal);
}

void FSolidCompanySelect::SelectNumberedOption(const int32 Ordinal)
{
	SelectNumber(Ordinal);
}

void FSolidCompanySelect::SelectCompany(const int32 NewIndex)
{
	if (NewIndex < 0 || NewIndex >= Count)
	{
		return;
	}
	Index = NewIndex;
	Group = EGroup::List;
	RefreshPage();
}

void FSolidCompanySelect::SelectButton(const ESolidCompanySelectButton Which)
{
	Group = EGroup::Button;
	Button = Which;
	RefreshPage();
}

bool FSolidCompanySelect::SelectOptionWithText(const FString& Text)
{
	for (int32 Choice = 0; Choice < Rows.Num(); ++Choice)
	{
		if (Rows[Choice].CompanyName == Text)
		{
			SelectCompany(Choice);
			return true;
		}
	}
	for (int32 ButtonIndex = 0; ButtonIndex < ButtonCount; ++ButtonIndex)
	{
		const ESolidCompanySelectButton Which = static_cast<ESolidCompanySelectButton>(ButtonIndex);
		if (Text == Label(Which))
		{
			SelectButton(Which);
			return true;
		}
	}
	return false;
}

bool FSolidCompanySelect::SelectAt(const float X, const float Y)
{
	for (int32 Choice = 0; Choice < RowWidgets.Num(); ++Choice)
	{
		if (SolidUiLook::Contains(RowWidgets[Choice], X, Y))
		{
			SelectCompany(Choice);
			return false;
		}
	}
	for (int32 ButtonIndex = 0; ButtonIndex < ButtonWidgets.Num(); ++ButtonIndex)
	{
		if (SolidUiLook::Contains(ButtonWidgets[ButtonIndex], X, Y))
		{
			SelectButton(static_cast<ESolidCompanySelectButton>(ButtonIndex));
			return true;
		}
	}
	return false;
}

bool FSolidCompanySelect::TakeChosen()
{
	const bool bWasChosen = bChosen;
	bChosen = false;
	return bWasChosen;
}

bool FSolidCompanySelect::ConfirmButton(UWorld* LiveWorld)
{
	if (!IsOpen() || !IsButtonFocused())
	{
		return false;
	}
	if (Button == ESolidCompanySelectButton::Quit)
	{
		return true;
	}
	USolidGameInstance* Game = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	if (!Game)
	{
		return false;
	}
	if (Button == ESolidCompanySelectButton::New)
	{
		Game->StartNewCompany();
		return true;
	}
	if (HasCompany())
	{
		Game->ConfirmCompanyChoice(Index);
		return true;
	}
	return false;
}

bool FSolidCompanySelect::HandlesOverlayClick() const
{
	return true;
}

bool FSolidCompanySelect::TakePendingConfirmClick()
{
	return TakeChosen();
}

bool FSolidCompanySelect::ConfirmAfterSelect()
{
	return true;
}

FSolidPanelResult FSolidCompanySelect::Confirm(UWorld* LiveWorld)
{
	FSolidPanelResult Result;
	if (!ConfirmButton(LiveWorld))
	{
		return Result;
	}
	if (GetButton() == ESolidCompanySelectButton::Quit)
	{
		Result.Action = ESolidUiAction::Quit;
		return Result;
	}
	Result.bHideSelf = true;
	return Result;
}

void FSolidCompanySelect::RefreshPage()
{
	Widget.Reset();
	if (IsOpen())
	{
		BuildWidget();
	}
}

void FSolidCompanySelect::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateFontInfo Font = SolidUiLook::Font();
	RowWidgets.Reset();
	ButtonWidgets.Reset();
	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Body->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 12.f))
		[
			SolidUiLook::Line(Title, Palette.Title, SolidUiLook::TitleFont())
		];

	TSharedRef<SHorizontalBox> Header = SNew(SHorizontalBox);
	Header->AddSlot()
		.AutoWidth()
		.Padding(FMargin(0.f, 0.f, 28.f, 0.f))
		[
			SNew(SBox)
			.WidthOverride(48.f)
			[
				SolidUiLook::Line(TEXT(" "), Palette.Title, Font)
			]
		];
	for (int32 Column = 0; Column < USolidGameInstance::CompanyColumnCount; ++Column)
	{
		Header->AddSlot()
			.AutoWidth()
			.Padding(FMargin(0.f, 0.f, 28.f, 0.f))
			[
				SolidUiLook::Line(USolidGameInstance::CompanyColumnTitle(Column), Palette.Title, Font)
			];
	}
	Body->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			Header
		];

	for (int32 Choice = 0; Choice < Rows.Num(); ++Choice)
	{
		const bool bSelected = IsListFocused() && Choice == Index;
		const FLinearColor Color = bSelected ? Palette.Title : Palette.Ink;
		const FSolidCompanyListRow& Row = Rows[Choice];
		const FString* Cells[] = {
			&Row.CompanyName, &Row.PlayerTitle, &Row.CaptainLocation, &Row.Modified };
		TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		Line->AddSlot()
			.AutoWidth()
			.Padding(FMargin(0.f, 0.f, 28.f, 0.f))
			[
				SNew(SBox)
				.WidthOverride(48.f)
				[
					SolidUiLook::Line(
						FString::Printf(TEXT("%s  %d"), bSelected ? TEXT(">") : TEXT(" "), Choice + 1),
						Color,
						Font)
				]
			];
		for (int32 Column = 0; Column < USolidGameInstance::CompanyColumnCount; ++Column)
		{
			Line->AddSlot()
				.AutoWidth()
				.Padding(FMargin(0.f, 0.f, 28.f, 0.f))
				[
					SolidUiLook::Line(*Cells[Column], Color, Font)
				];
		}
		RowWidgets.Add(Line);
		Body->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, 0.f, 0.f, 4.f))
			[
				Line
			];
	}

	const FString Hint = FString::Printf(
		TEXT("1-%d, click, Up/Down, Left/Right, Enter"),
		FMath::Max(Rows.Num(), 1));
	Body->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 12.f, 0.f, 16.f))
		[
			SolidUiLook::Line(Hint, Palette.Hint, Font)
		];

	TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
	auto AddButton = [&](const ESolidCompanySelectButton Which, const bool bLit, const bool bEnabled)
	{
		TSharedPtr<SWidget> Choice;
		if (!bEnabled)
		{
			Choice = SolidUiLook::DisabledButton(Label(Which));
		}
		else if (bLit)
		{
			Choice = SolidUiLook::SelectedButton(
				Label(Which),
				FOnClicked::CreateLambda([this, Which]()
				{
					SelectButton(Which);
					bChosen = true;
					return FReply::Handled();
				}));
		}
		else
		{
			Choice = SolidUiLook::UnselectedButton(
				Label(Which),
				FOnClicked::CreateLambda([this, Which]()
				{
					SelectButton(Which);
					bChosen = true;
					return FReply::Handled();
				}));
		}
		ButtonWidgets.Add(Choice);
		Buttons->AddSlot()
			.AutoWidth()
			.Padding(FMargin(12.f, 0.f))
			[
				Choice.ToSharedRef()
			];
	};
	AddButton(ESolidCompanySelectButton::Ok, IsOkLit(), HasCompany());
	AddButton(ESolidCompanySelectButton::New, IsNewLit(), true);
	AddButton(ESolidCompanySelectButton::Quit, IsQuitLit(), true);
	Body->AddSlot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		[
			Buttons
		];

	Widget = SolidUiLook::MenuPanel(Body);
}
