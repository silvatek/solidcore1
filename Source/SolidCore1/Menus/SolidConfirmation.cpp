#include "SolidConfirmation.h"

#include "UI/SolidUiManager.h"
#include "UI/SolidUiTheme.h"
#include "UI/SolidUiLook.h"
#include "Widgets/SBoxPanel.h"

const TCHAR* FSolidConfirmation::Label(const ESolidConfirmationButton Button)
{
	return Button == ESolidConfirmationButton::Ok ? TEXT("OK") : TEXT("Cancel");
}

const FString& FSolidConfirmation::GetMessage() const
{
	return MessageText;
}

ESolidConfirmationButton FSolidConfirmation::GetButton() const
{
	return Button;
}

void FSolidConfirmation::Open(const FString& Message)
{
	MessageText = Message;
	Button = ESolidConfirmationButton::Ok;
	FSolidUiPanel::Open();
	Widget.Reset();
	BuildWidget();
}

void FSolidConfirmation::Select(const ESolidConfirmationButton Next)
{
	Button = Next;
	RefreshButtons();
}

void FSolidConfirmation::SelectNumberedOption(const int32 Index)
{
	if (Index < 0 || Index >= ButtonCount)
	{
		return;
	}
	Select(static_cast<ESolidConfirmationButton>(Index));
	RequestNumber();
}

void FSolidConfirmation::Move(const int32 Delta)
{
	const int32 Index = static_cast<int32>(Button);
	int32 Wrapped = (Index + Delta) % ButtonCount;
	if (Wrapped < 0)
	{
		Wrapped += ButtonCount;
	}
	Button = static_cast<ESolidConfirmationButton>(Wrapped);
	RefreshButtons();
}

void FSolidConfirmation::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	Body = SNew(SVerticalBox);
	Body->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 16.f))
		[
			SolidUiLook::Line(MessageText, Palette.Title, SolidUiLook::TitleFont())
		];
	Buttons = SNew(SHorizontalBox);
	Body->AddSlot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		[
			Buttons.ToSharedRef()
		];
	RefreshButtons();
	Widget = SolidUiLook::MenuPanel(Body.ToSharedRef());
}

void FSolidConfirmation::RefreshButtons()
{
	if (!Buttons.IsValid())
	{
		return;
	}
	Buttons->ClearChildren();
	ButtonWidgets.Reset();
	for (int32 Index = 0; Index < ButtonCount; ++Index)
	{
		const ESolidConfirmationButton Choice = static_cast<ESolidConfirmationButton>(Index);
		const FString LabelText = Label(Choice);
		TSharedPtr<SWidget> ChoiceWidget;
		if (Choice == Button)
		{
			ChoiceWidget = SolidUiLook::SelectedButton(
				LabelText,
				FOnClicked::CreateLambda([this, Choice]()
				{
					Select(Choice);
					bChosen = true;
					return FReply::Handled();
				}));
		}
		else
		{
			ChoiceWidget = SolidUiLook::UnselectedButton(
				LabelText,
				FOnClicked::CreateLambda([this, Choice]()
				{
					Select(Choice);
					bChosen = true;
					return FReply::Handled();
				}));
		}
		ButtonWidgets.Add(ChoiceWidget);
		Buttons->AddSlot()
			.AutoWidth()
			.Padding(FMargin(12.f, 0.f))
			[
				ChoiceWidget.ToSharedRef()
			];
	}
}

bool FSolidConfirmation::SelectOptionWithText(const FString& Text)
{
	for (int32 Index = 0; Index < ButtonCount; ++Index)
	{
		const ESolidConfirmationButton Choice = static_cast<ESolidConfirmationButton>(Index);
		if (Text == Label(Choice))
		{
			Select(Choice);
			return true;
		}
	}
	return false;
}

bool FSolidConfirmation::SelectAt(const float X, const float Y)
{
	for (int32 Index = 0; Index < ButtonWidgets.Num(); ++Index)
	{
		if (SolidUiLook::Contains(ButtonWidgets[Index], X, Y))
		{
			Select(static_cast<ESolidConfirmationButton>(Index));
			return true;
		}
	}
	return false;
}

bool FSolidConfirmation::ButtonAbsoluteCenter(const ESolidConfirmationButton Choice, FVector2D& OutCenter) const
{
	const int32 Index = static_cast<int32>(Choice);
	if (!ButtonWidgets.IsValidIndex(Index) || !ButtonWidgets[Index].IsValid())
	{
		return false;
	}
	const FGeometry& Geometry = ButtonWidgets[Index]->GetCachedGeometry();
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X <= 0.f || Size.Y <= 0.f)
	{
		return false;
	}
	OutCenter = Geometry.LocalToAbsolute(Size * 0.5f);
	return true;
}

bool FSolidConfirmation::TakeChosen()
{
	const bool bWasChosen = bChosen;
	bChosen = false;
	return bWasChosen;
}

bool FSolidConfirmation::HandlesOverlayClick() const
{
	return true;
}

bool FSolidConfirmation::TakePendingConfirmClick()
{
	return TakeChosen();
}

bool FSolidConfirmation::ConfirmAfterSelect()
{
	return true;
}

FSolidPanelResult FSolidConfirmation::Confirm(UWorld* LiveWorld)
{
	(void)LiveWorld;
	FSolidPanelResult Result;
	if (!IsOpen())
	{
		return Result;
	}
	Result.bHideSelf = true;
	if (Button == ESolidConfirmationButton::Ok)
	{
		Result.Action = ESolidUiAction::Quit;
	}
	return Result;
}
