#include "SolidUiPanel.h"

#include "SolidUiLook.h"
#include "Widgets/Input/SButton.h"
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
}

TSharedPtr<SWidget> FSolidUiPanel::GetWidget()
{
	if (!Widget.IsValid())
	{
		BuildWidget();
	}
	return Widget;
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

void FSolidUiPanel::SetCloseHandler(TFunction<void()> Handler)
{
	CloseHandler = MoveTemp(Handler);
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
