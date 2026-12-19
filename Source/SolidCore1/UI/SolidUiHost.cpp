#include "SolidUiHost.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"

bool FSolidUiHost::IsShowing() const
{
	return Page.IsValid();
}

void FSolidUiHost::Show(UWorld* InWorld, const TSharedRef<SWidget>& InPage)
{
	Hide();
	if (!InWorld)
	{
		return;
	}
	UGameViewportClient* Viewport = InWorld->GetGameViewport();
	if (!Viewport)
	{
		return;
	}
	World = InWorld;
	Page = InPage;
	Viewport->AddViewportWidgetContent(InPage, 100);
}

void FSolidUiHost::Hide()
{
	if (!Page.IsValid())
	{
		World.Reset();
		return;
	}
	if (UWorld* LiveWorld = World.Get())
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Page.ToSharedRef());
		}
	}
	Page.Reset();
	World.Reset();
}
