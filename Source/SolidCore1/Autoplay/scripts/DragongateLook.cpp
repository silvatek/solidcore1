#include "SolidAutoPlay.h"

#include "Towns/SolidTowns.h"

using FStep = FSolidAutoPlay::FStep;

const FStep FSolidAutoPlay::DragongateLook[FSolidAutoPlay::DragongateLookCount] = {
	FStep::PortalToMarker(
		TEXT("Portal to Dragongate"),
		ESolidWorldChartMarkKind::Town,
		TEXT("Dragongate"),
		0.f,
		-400.f),
	FStep::FaceDirection(TEXT("Face south"), SolidTowns::SignFacesSouthYawDeg),
	FStep::EnableSight(TEXT("Enable true sight"), ESolidSight::True),
	FStep::Pause(3.f, TEXT("Pause")),
	FStep::TakePlayshot(TEXT("Take playshot")),
};
