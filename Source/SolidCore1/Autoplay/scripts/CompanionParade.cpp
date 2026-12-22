#include "SolidAutoPlay.h"

#include "Towns/SolidTowns.h"

using FStep = FSolidAutoPlay::FStep;

const FStep FSolidAutoPlay::Parade[FSolidAutoPlay::ParadeCount] = {
	FStep::PortalToMarker(
		TEXT("Portal to Dragongate"),
		ESolidWorldChartMarkKind::Town,
		TEXT("Dragongate"),
		0.f,
		-1000.f),
	FStep::BuildSquad(TEXT("Build squad Sam"), TEXT("Sam")).ClosePage(),
	FStep::FaceDirection(TEXT("Face south"), SolidTowns::SignFacesSouthYawDeg),
	FStep::SelectBattlePlan(TEXT("Form Parade"), TEXT("Parade")),
	FStep::EnableSight(TEXT("Enable true sight"), ESolidSight::True),
	FStep::Pause(3.f, TEXT("Pause")),
	FStep::TakePlayshot(TEXT("Take playshot")),
};
