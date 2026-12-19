#include "SolidUiHost.h"

#include "SolidUiPanel.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"

bool FSolidUiHost::IsShowing() const
{
	return Panel != nullptr;
}

FSolidUiPanel* FSolidUiHost::GetPanel() const
{
	return Panel;
}

void FSolidUiHost::Show(UWorld* InWorld, FSolidUiPanel& InPanel)
{
	Hide();
	Panel = &InPanel;
	Panel->Open();
	Widget = Panel->GetWidget();
	World = InWorld;
	if (!InWorld || !Widget.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Viewport = InWorld->GetGameViewport())
	{
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 40);
	}
}

void FSolidUiHost::Hide()
{
	if (Widget.IsValid())
	{
		if (UWorld* LiveWorld = World.Get())
		{
			if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
			{
				Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
			}
		}
	}
	if (Panel)
	{
		Panel->Close();
	}
	Widget.Reset();
	Panel = nullptr;
	World.Reset();
}
