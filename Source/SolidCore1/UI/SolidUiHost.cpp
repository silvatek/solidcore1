#include "SolidUiHost.h"

#include "SolidUiPanel.h"

bool FSolidUiHost::IsShowing() const
{
	return Panel != nullptr;
}

FSolidUiPanel* FSolidUiHost::GetPanel() const
{
	return Panel;
}

void FSolidUiHost::Show(FSolidUiPanel& InPanel)
{
	Hide();
	Panel = &InPanel;
	Panel->Open();
}

void FSolidUiHost::Hide()
{
	if (!Panel)
	{
		return;
	}
	Panel->Close();
	Panel = nullptr;
}
