#include "SolidMessagePopup.h"

bool FSolidMessagePopup::IsOpen() const
{
	return bOpen;
}

const FString& FSolidMessagePopup::GetText() const
{
	return MessageText;
}

const FString& FSolidMessagePopup::GetId() const
{
	return MessageId;
}

void FSolidMessagePopup::Show(const TCHAR* InMessageId, const TCHAR* Text)
{
	MessageId = InMessageId ? InMessageId : TEXT("");
	MessageText = Text ? Text : TEXT("");
	bOpen = !MessageText.IsEmpty();
}

void FSolidMessagePopup::Close()
{
	bOpen = false;
	MessageId.Reset();
	MessageText.Reset();
}
