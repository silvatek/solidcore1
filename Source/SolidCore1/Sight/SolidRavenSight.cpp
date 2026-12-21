#include "SolidCharacter.h"
#include "SolidGameMode.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Company/SolidCompanionCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Math/RotationMatrix.h"
#include "Sight/SolidSightManager.h"
#include "Terrain/SolidTerrainMap.h"
#include "Terrain/SolidTerrainStreamer.h"

void USolidSightManager::ApplyRavenSightCamera(ASolidCharacter* Captain)
{
	if (!Captain || !Captain->CameraBoom)
	{
		return;
	}

	Captain->CameraBoom->TargetArmLength = UserZoomArmLength;
	Captain->CameraBoom->TargetOffset = FVector::ZeroVector;
	Captain->CameraBoom->SocketOffset = FVector::ZeroVector;
	ClearTerrainLift();
	Captain->CameraBoom->bEnableCameraLag = true;
	Captain->CameraBoom->bDoCollisionTest = true;
}


