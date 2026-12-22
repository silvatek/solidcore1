#include "SolidAutoPlay.h"

using FStep = FSolidAutoPlay::FStep;

const FSolidAutoPlay::FStep FSolidAutoPlay::Furniture[FSolidAutoPlay::FurnitureCount] = {
	FStep::PortalToMarker(
		TEXT("Portal to Dragongate"),
		ESolidWorldChartMarkKind::Town,
		TEXT("Dragongate"),
		0.f,
		-1000.f),
	FStep::WalkToMarker(TEXT("Walk to the Imperious site"), ESolidWorldChartMarkKind::StrongholdSite, TEXT("Imperious")),
	FStep::ChooseStronghold(TEXT("Choose Imperious Tower"), ESolidStrongholdSize::Imperious, ESolidStrongholdType::Tower),
	FStep::WakeInStronghold(TEXT("Wake in the tower")),
	FStep::OpenFurnishings(TEXT("Open furnishings")),
	FStep::Pause(1.f, TEXT("Pause with furnishings open")),
	FStep::TakePlayshot(TEXT("Take playshot of the furnishings panel")),
	FStep::SelectFurniturePiece(TEXT("Select the chest"), TEXT("Chest")),
	FStep::TakePlayshot(TEXT("Take playshot of the selected chest")),
	FStep::TurnFurniture(TEXT("Turn the chest 60 degrees")),
	FStep::TakePlayshot(TEXT("Take playshot of the turned chest")),
	FStep::MoveFurniture(TEXT("Move the chest 2 hexes"), 2),
	FStep::TakePlayshot(TEXT("Take playshot of the moved chest")),
	FStep::DragFurnishing(TEXT("Drag the small table"), TEXT("Small Table")),
	FStep::TakePlayshot(TEXT("Take playshot of the placed table")),
	FStep::ToggleArrange(TEXT("Close furnishings")),
};
