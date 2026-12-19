#include "SolidUiPage.h"

bool FSolidUiPage::IsOpen() const
{
	return bOpen;
}

void FSolidUiPage::Open()
{
	bOpen = true;
}

void FSolidUiPage::Close()
{
	bOpen = false;
}
