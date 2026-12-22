#include "SolidAutoPlay.h"

using FStep = FSolidAutoPlay::FStep;

const FStep FSolidAutoPlay::Playshot[FSolidAutoPlay::PlayshotCount] = {
	FStep::Pause(3.f, TEXT("Pause")),
	FStep::TakePlayshot(TEXT("Take playshot")),
};
