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
	FStep::Pause(1.f, TEXT("Pause in the tower")),
	FStep::EnableSight(TEXT("Switch to True Sight"), ESolidSight::True),
	FStep::TakePlayshot(TEXT("Take playshot of the hidden grid")),
	FStep::EnableSight(TEXT("Switch to Raven Sight"), ESolidSight::Raven),
	FStep::ToggleArrange(TEXT("Start arrange furniture")),
	FStep::Pause(1.f, TEXT("Pause after arrange")),
	FStep::TakePlayshot(TEXT("Take playshot of arrange")),
	FStep::OpenFurnishings(TEXT("Open furnishings")),
	FStep::Pause(3.f, TEXT("Pause on furnishings")),
	FStep::TakePlayshot(TEXT("Take playshot of furnishings")),
	FStep::ClickFurnishingRow(TEXT("Choose Small Table"), 4),
	FStep::Pause(1.f, TEXT("Pause on the held table")),
	FStep::PlaceFurnishing(TEXT("Put the small table down")),
	FStep::Pause(1.f, TEXT("Pause on the placed table")),
	FStep::TakePlayshot(TEXT("Take playshot of the placed table")),
	FStep::ToggleArrange(TEXT("Leave arrange furniture")),
};
