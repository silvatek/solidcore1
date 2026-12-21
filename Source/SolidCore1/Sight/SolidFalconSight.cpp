#include "SolidFalconSight.h"
#include "SolidCharacter.h"
#include "SolidGameMode.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Math/RotationMatrix.h"
#include "Terrain/SolidTerrainMap.h"
#include "Terrain/SolidTerrainStreamer.h"

#include "Sight/SolidSightManager.h"

void USolidSightManager::ApplyFalconSightCamera(ASolidCharacter* Captain)
{
	if (!Captain || !Captain->CameraBoom)
	{
		return;
	}

	const FRotator ArmRot = Captain->CameraBoom->GetTargetRotation();
	const FVector Origin = Captain->CameraBoom->GetComponentLocation();
	const FVector2D CaptainXY(Origin.X, Origin.Y);
	FVector2D Horizontal = FVector2D::ZeroVector;
	float GroundZ = Origin.Z;
	if (UWorld* LiveWorld = Captain->GetWorld())
	{
		if (const ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(LiveWorld))
		{
			if (const USolidTerrainMap* Map = Streamer->GetTerrainMap())
			{
				if (Map->IsBuilt())
				{
					const float MaxCm = FVector2D::Distance(Map->GetWorldMinXY(), Map->GetWorldMaxXY());
					const FVector2D Stand = SolidSight::FalconClearXY(
						CaptainXY,
						ArmRot,
						200.f,
						MaxCm,
						[Map](const FVector2D& At)
						{
							return SolidSight::CameraGroundFog(*Map, At.X, At.Y);
						});
					Horizontal = Stand - CaptainXY;
				}
			}
			GroundZ = Streamer->GetHeightAt(Origin + FVector(Horizontal.X, Horizontal.Y, 0.f))
				+ Streamer->CollisionHeightBias;
		}
	}

	const float Alpha = SolidSight::FalconZoomAlpha(UserZoomArmLength, CameraZoomMin, CameraZoomMax);
	const FVector WorldOffset(
		Horizontal.X,
		Horizontal.Y,
		GroundZ + SolidSight::FalconHeightCm(Alpha) - Origin.Z);

	Captain->CameraBoom->TargetArmLength = 0.f;
	Captain->CameraBoom->TargetOffset = FVector::ZeroVector;
	Captain->CameraBoom->SocketOffset = FRotationMatrix(ArmRot).InverseTransformVector(WorldOffset);
	Captain->CameraBoom->bEnableCameraLag = false;
	Captain->CameraBoom->bDoCollisionTest = false;
}

void USolidSightManager::AimFalconAtCaptain(ASolidCharacter* Captain)
{
	if (!Captain || !Captain->CameraBoom)
	{
		return;
	}

	ApplyFalconSightCamera(Captain);
	if (!Captain->Controller)
	{
		return;
	}

	const FRotator ArmRot = Captain->CameraBoom->GetTargetRotation();
	const FVector Camera = Captain->CameraBoom->GetComponentLocation()
		+ FRotationMatrix(ArmRot).TransformVector(Captain->CameraBoom->SocketOffset);
	Captain->Controller->SetControlRotation(SolidSight::FalconLookAtCaptain(Camera, Captain->GetActorLocation()));
	ApplyFalconSightCamera(Captain);
}
