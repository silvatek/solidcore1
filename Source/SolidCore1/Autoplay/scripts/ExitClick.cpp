#include "SolidAutoPlay.h"

using FStep = FSolidAutoPlay::FStep;

const FSolidAutoPlay::FStep FSolidAutoPlay::ExitClick[FSolidAutoPlay::ExitClickCount] = {
	FStep::Pause(3.f, TEXT("Pause")),
	FStep::OpenMainMenu(TEXT("Open the main menu")),
	FStep::SelectMenuItem(TEXT("Select Exit Game"), 7),
	FStep::Pause(1.f, TEXT("Pause on the Exit Game dialog")),
	FStep::ClickButton(TEXT("Click Cancel"), TEXT("Cancel")),
};
