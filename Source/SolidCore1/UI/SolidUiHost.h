#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

class FSolidUiPanel;
class UWorld;

/**
 * The host for the game's interactive panels.
 * It puts the open panel on screen, keeps that panel there while the player uses it,
 * and takes the panel down when the panel closes.
 * The host is the UI the player is looking at. A closed host shows no panel.
 *
 * One host owns that screen life for every panel. The game shows one interactive
 * panel at a time, so one place decides which panel is up and when it leaves.
 * A panel then stays the panel: its own state, its own look, and its own answers.
 * If each panel put itself on screen and took itself down, every panel would also
 * own the shared job of opening, covering, and closing the UI.
 */
class FSolidUiHost
{
public:
	bool IsShowing() const;
	FSolidUiPanel* GetPanel() const;
	void Show(UWorld* World, FSolidUiPanel& Panel);
	void Hide();

private:
	TWeakObjectPtr<UWorld> World;
	FSolidUiPanel* Panel = nullptr;
	TSharedPtr<SWidget> Widget;
};
