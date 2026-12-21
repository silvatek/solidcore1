#include "SolidTrueSight.h"
#include "SolidCharacter.h"
#include "GameFramework/SpringArmComponent.h"

#include "Sight/SolidSightManager.h"

void USolidSightManager::ApplyTrueSightCamera(ASolidCharacter* Captain)
{
	if (!Captain || !Captain->CameraBoom)
	{
		return;
	}

	Captain->CameraBoom->TargetArmLength = 0.f;
	Captain->CameraBoom->TargetOffset = FVector(0.f, 0.f, SolidSight::TrueSightEyeHeightCm);
	Captain->CameraBoom->SocketOffset = FVector(SolidSight::TrueSightForwardCm, 0.f, 0.f);
	Captain->CameraBoom->bEnableCameraLag = false;
	Captain->CameraBoom->bDoCollisionTest = false;
}
