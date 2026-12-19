#include "SolidUiPanel.h"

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
