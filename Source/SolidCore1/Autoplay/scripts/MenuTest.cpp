#include "SolidAutoPlay.h"

using FStep = FSolidAutoPlay::FStep;

const FStep FSolidAutoPlay::MenuTest[FSolidAutoPlay::MenuTestCount] = {
	FStep::Pause(3.f, TEXT("Pause")),
	FStep::OpenMainMenu(TEXT("Open the main menu")),
	FStep::Pause(3.f, TEXT("Pause on the main menu")),
	FStep::TakePlayshot(TEXT("Take playshot of the main menu")),
	FStep::SelectMenuItem(TEXT("Select Credits"), 6),
	FStep::Pause(3.f, TEXT("Pause on credits")),
	FStep::TakePlayshot(TEXT("Take playshot of credits")),
	FStep::ClickButton(TEXT("Close credits"), TEXT("Close")),
	FStep::OpenMainMenu(TEXT("Open the main menu again")),
	FStep::Pause(3.f, TEXT("Pause on the main menu")),
	FStep::SelectMenuItem(TEXT("Select Use portal"), 1),
	FStep::Pause(3.f, TEXT("Pause on the portal destinations")),
	FStep::TakePlayshot(TEXT("Take playshot of the portal destinations")),
	FStep::CancelPanel(TEXT("Cancel the portal destinations")),
	FStep::AddJournalRecord(TEXT("Add the first journal record"), TEXT("The company left Iglin")),
	FStep::AddJournalRecord(TEXT("Add the second journal record"), TEXT("The company reached the cave")),
	FStep::OpenMainMenu(TEXT("Open the main menu for the journal")),
	FStep::SelectMenuItem(TEXT("Select Journal"), 2),
	FStep::Pause(3.f, TEXT("Pause on the journal")),
	FStep::TakePlayshot(TEXT("Take playshot of the journal")),
	FStep::CancelPanel(TEXT("Cancel the journal")),
};
