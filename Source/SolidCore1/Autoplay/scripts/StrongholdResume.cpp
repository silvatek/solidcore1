#include "SolidAutoPlay.h"

using FStep = FSolidAutoPlay::FStep;

const FStep FSolidAutoPlay::StrongholdResume[FSolidAutoPlay::StrongholdResumeCount] = {
	FStep::WakeInStronghold(TEXT("Wake in the stronghold")),
	FStep::Pause(3.f, TEXT("Pause")),
	FStep::TakePlayshot(TEXT("Take playshot")),
};
