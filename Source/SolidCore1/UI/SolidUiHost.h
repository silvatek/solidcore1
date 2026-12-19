#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

class UWorld;

/**
 * The host for the game's interactive pages.
 * It puts the open page on screen, keeps that page there while the player uses it,
 * and takes the page down when the page closes.
 * The host is the UI the player is looking at. A closed host shows no page.
 *
 * One host owns that screen life for every page. The game shows one interactive
 * page at a time, so one place decides which page is up and when it leaves.
 * A page then stays the page: its own state, its own look, and its own answers.
 * If each page put itself on screen and took itself down, every page would also
 * own the shared job of opening, covering, and closing the UI.
 */
class FSolidUiHost
{
public:
	bool IsShowing() const;
	void Show(UWorld* World, const TSharedRef<SWidget>& Page);
	void Hide();

private:
	TWeakObjectPtr<UWorld> World;
	TSharedPtr<SWidget> Page;
};
