#include "SolidAutoPlay.h"

using FStep = FSolidAutoPlay::FStep;

const FStep FSolidAutoPlay::CaveStop[FSolidAutoPlay::CaveStopCount] = {
	FStep::WalkToMarker(TEXT("Walk to Iglin Bridge encounter"), ESolidWorldChartMarkKind::Encounter, TEXT("Iglin Bridge")),
	FStep::WakeInStronghold(TEXT("Wake in the cave")),
	FStep::Pause(3.f, TEXT("Pause")),
	FStep::TakePlayshot(TEXT("Take playshot")),
};
