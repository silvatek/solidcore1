#include "SolidAutoPlay.h"

using FStep = FSolidAutoPlay::FStep;

const FStep FSolidAutoPlay::SquadBuilder[FSolidAutoPlay::SquadBuilderCount] = {
	FStep::PortalToMarker(
		TEXT("Portal to Dragongate"),
		ESolidWorldChartMarkKind::Town,
		TEXT("Dragongate"),
		0.f,
		-1000.f),
	FStep::BuildSquad(TEXT("Build squad Sam"), TEXT("Sam")),
	FStep::Pause(3.f, TEXT("Pause on the squad builder")),
	FStep::TakePlayshot(TEXT("Take playshot of the squad builder")),
};
