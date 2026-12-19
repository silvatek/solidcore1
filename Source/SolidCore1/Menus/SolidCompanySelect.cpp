#include "SolidCompanySelect.h"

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
		return;
	}
	if (Count <= 0)
	{
		return;
	}
	if (!HasCompany())
	{
		Index = Delta < 0 ? Count - 1 : 0;
		return;
	}
	int32 Next = Index + Delta;
	Next %= Count;
	if (Next < 0)
	{
		Next += Count;
	}
	Index = Next;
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
		return;
	}
	Group = EGroup::List;
}

void FSolidCompanySelect::SelectNumber(const int32 Ordinal)
{
	SelectCompany(Ordinal);
}

void FSolidCompanySelect::SelectCompany(const int32 NewIndex)
{
	if (NewIndex < 0 || NewIndex >= Count)
	{
		return;
	}
	Index = NewIndex;
	Group = EGroup::List;
}

void FSolidCompanySelect::SelectButton(const ESolidCompanySelectButton Which)
{
	Group = EGroup::Button;
	Button = Which;
}
