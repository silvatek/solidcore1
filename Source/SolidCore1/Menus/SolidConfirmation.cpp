#include "SolidConfirmation.h"

const TCHAR* FSolidConfirmation::Label(const ESolidConfirmationButton Button)
{
	return Button == ESolidConfirmationButton::Ok ? TEXT("OK") : TEXT("Cancel");
}

bool FSolidConfirmation::IsOpen() const
{
	return bOpen;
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
	bOpen = true;
	MessageText = Message;
	Button = ESolidConfirmationButton::Ok;
}

void FSolidConfirmation::Close()
{
	bOpen = false;
}

void FSolidConfirmation::Select(const ESolidConfirmationButton Next)
{
	Button = Next;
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
}
