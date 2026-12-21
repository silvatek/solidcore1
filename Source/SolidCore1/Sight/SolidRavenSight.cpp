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

void ASolidCharacter::ApplyRavenSightCamera()
{
	if (!CameraBoom)
	{
		return;
	}

	CameraBoom->TargetArmLength = GetUserZoomArmLength();
	CameraBoom->TargetOffset = FVector::ZeroVector;
	CameraBoom->SocketOffset = FVector::ZeroVector;
	if (UWorld* LiveWorld = GetWorld())
	{
		if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->GetSightManager().ClearTerrainLift();
		}
	}
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->bDoCollisionTest = true;
}


