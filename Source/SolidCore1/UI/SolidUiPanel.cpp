#include "SolidUiPanel.h"

#include "SolidUiLook.h"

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
