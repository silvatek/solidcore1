#include "Sight/SolidSightManager.h"

#include "SolidCharacter.h"
#include "SolidCore1.h"
#include "SolidGameInstance.h"
#include "SolidGameMode.h"
#include "SolidPlayerController.h"
#include "SolidSight.h"
#include "Camera/CameraComponent.h"
#include "Company/SolidCompanionCharacter.h"
#include "Company/SolidSquadBuilder.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HUD/SolidPointer.h"
#include "InputCoreTypes.h"
#include "Math/RotationMatrix.h"
#include "Strongholds/Furnishings/SolidArrange.h"
#include "Terrain/SolidTerrainMap.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "TimerManager.h"

USolidSightManager::~USolidSightManager()
{
	UnbindInput();
}

void USolidSightManager::UnbindInput()
{
	if (APlayerController* PC = InputOwner.Get())
	{
		if (UInputComponent* Bound = Input.Get())
		{
			PC->PopInputComponent(Bound);
		}
	}
	Input.Reset();
	InputOwner.Reset();
	World.Reset();
}

void USolidSightManager::BindInput(UWorld* LiveWorld)
{
	if (!LiveWorld || Input.IsValid())
	{
		return;
	}
	World = LiveWorld;
	APlayerController* PC = LiveWorld->GetFirstPlayerController();
	if (!PC)
	{
		TWeakObjectPtr<USolidSightManager> Self(this);
		TWeakObjectPtr<UWorld> WeakWorld = LiveWorld;
		LiveWorld->GetTimerManager().SetTimerForNextTick([Self, WeakWorld]()
		{
			if (USolidSightManager* Manager = Self.Get())
			{
				Manager->BindInput(WeakWorld.Get());
			}
		});
		return;
	}

	UInputComponent* Bound = NewObject<UInputComponent>(this);
	Bound->RegisterComponent();
	Bound->bBlockInput = false;
	Bound->BindKey(EKeys::F9, IE_Pressed, this, &USolidSightManager::ToggleSightFromInput);
	Bound->BindKey(SolidSight::ControllerToggleKey(), IE_Pressed, this, &USolidSightManager::ToggleSightFromInput);
	Bound->BindAxisKey(EKeys::MouseWheelAxis, this, &USolidSightManager::Zoom);
	Bound->BindAxisKey(EKeys::Gamepad_RightX, this, &USolidSightManager::LookFromStick);
	Bound->BindAxisKey(EKeys::Gamepad_RightY, this, &USolidSightManager::LookFromStick);
	PC->PushInputComponent(Bound);
	Input = Bound;
	InputOwner = PC;
}

void USolidSightManager::ToggleSightFromInput()
{
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	if (!Captain)
	{
		return;
	}
	ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>();
	if ((GameMode && GameMode->GetUiManager().IsOverlaid()) || Captain->IsSquadFormationDrillActive())
	{
		return;
	}

	SolidSight::FAvailable Available;
	Available.bRaven = true;
	Available.bFalcon = true;
	Available.bEagle = true;
	if (GameMode)
	{
		Available.bTrue = GameMode->IsSightEnabled(ESolidSight::True);
		Available.bRaven = GameMode->IsSightEnabled(ESolidSight::Raven);
		Available.bFalcon = GameMode->IsSightEnabled(ESolidSight::Falcon);
		Available.bEagle = GameMode->IsSightEnabled(ESolidSight::Eagle);
	}

	const ESolidSight Current = GetSight();
	const ESolidSight Next = SolidSight::Cycle(Current, Available);
	if (Next == Current)
	{
		UE_LOG(LogSolid, Warning, TEXT("Sight locked: %s"), SolidSight::Label(Current));
		return;
	}
	Captain->SetSight(Next);
}

void USolidSightManager::Zoom(const float Axis)
{
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!Captain || !GameMode)
	{
		return;
	}

	if (GameMode->GetUiManager().GetSquadBuilder().IsOpen())
	{
		float X = 0.f;
		float Y = 0.f;
		bool bHasPoint = PC->GetMousePosition(X, Y);
		if (!bHasPoint)
		{
			if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
			{
				FVector2D Position = FVector2D::ZeroVector;
				if (Viewport->GetMousePosition(Position))
				{
					X = Position.X;
					Y = Position.Y;
					bHasPoint = true;
				}
			}
		}
		if (bHasPoint)
		{
			FSolidSquadBuilder& SquadBuilderPanel = GameMode->GetUiManager().GetSquadBuilder();
			SquadBuilderPanel.Scroll(X, Y, Axis);
			SquadBuilderPanel.Refresh(LiveWorld);
			GameMode->GetUiManager().RefreshShownWidget();
		}
		return;
	}
	if (GameMode->GetUiManager().GetFurnishings().IsOpen())
	{
		if (!GameMode->GetUiManager().IsOverlaid())
		{
			const int32 Steps = FSolidArrange::WheelSteps(Axis);
			if (Steps != 0)
			{
				GameMode->GetUiManager().GetFurnishings().TurnArrangeFurniture(Steps);
			}
		}
		return;
	}
	if (GameMode->GetUiManager().IsOverlaid() || IsTrueSight())
	{
		return;
	}
	ApplyWheelZoom(Axis);
}

void USolidSightManager::LookFromStick(const float Axis)
{
	(void)Axis;
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!Captain || IsTrueSight())
	{
		return;
	}
	if (LastStickLookFrame == GFrameCounter)
	{
		return;
	}
	LastStickLookFrame = GFrameCounter;
	const USolidGameInstance* Instance = LiveWorld->GetGameInstance<USolidGameInstance>();
	if ((GameMode && GameMode->GetUiManager().IsOverlaid())
		|| Captain->IsSquadFormationDrillActive()
		|| (Instance && Instance->IsAutoPlayRunning()))
	{
		return;
	}

	const float LookX = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
	const float LookY = -PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	if (FMath::IsNearlyZero(LookX) && FMath::IsNearlyZero(LookY))
	{
		return;
	}
	Captain->AddControllerYawInput(LookX);
	Captain->AddControllerPitchInput(LookY);
}

void USolidSightManager::LookFromPointer()
{
	UWorld* LiveWorld = World.Get();
	ASolidPlayerController* PC = LiveWorld ? Cast<ASolidPlayerController>(LiveWorld->GetFirstPlayerController()) : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!Captain || IsTrueSight())
	{
		return;
	}
	const USolidGameInstance* Instance = LiveWorld->GetGameInstance<USolidGameInstance>();
	if ((GameMode && GameMode->GetUiManager().IsOverlaid())
		|| Captain->IsSquadFormationDrillActive()
		|| (Instance && Instance->IsAutoPlayRunning()))
	{
		return;
	}
	if (!SolidPointer::AllowsMouseLook(PC->IsRightMouseHeld()))
	{
		return;
	}

	FVector2D LookAxis = PC->GetMappedAxis2D(Captain->GetMouseLookAction());
	if (LookAxis.IsNearlyZero())
	{
		float DeltaX = 0.f;
		float DeltaY = 0.f;
		PC->GetInputMouseDelta(DeltaX, DeltaY);
		LookAxis = SolidPointer::MouseLookDelta(DeltaX, DeltaY);
	}
	if (!LookAxis.IsNearlyZero())
	{
		Captain->AddControllerYawInput(LookAxis.X);
		Captain->AddControllerPitchInput(LookAxis.Y);
	}
}

void USolidSightManager::ApplyScriptLook(ASolidCharacter* Captain, const FVector2D LookAxis)
{
	if (!Captain || IsTrueSight() || LookAxis.IsNearlyZero())
	{
		return;
	}
	Captain->AddControllerYawInput(LookAxis.X);
	Captain->AddControllerPitchInput(LookAxis.Y);
	if (APlayerController* PlayerController = Cast<APlayerController>(Captain->GetController()))
	{
		PlayerController->UpdateRotation(0.f);
		PlayerController->RotationInput = FRotator::ZeroRotator;
	}
}

void USolidSightManager::UpdateSquadCameraFraming(ASolidCharacter* Captain, const float DeltaTime)
{
	if (!Captain)
	{
		return;
	}
	if (UWorld* LiveWorld = Captain->GetWorld())
	{
		if (const ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().FreezesCamera())
			{
				return;
			}
		}
	}

	if (!IsEagleSight())
	{
		HideEagleSight(Captain);
	}

	if (IsTrueSight())
	{
		ApplyTrueSightCamera(Captain);
		return;
	}

	if (IsFalconSight())
	{
		AimFalconAtCaptain(Captain);
		return;
	}

	if (IsEagleSight())
	{
		ApplyEagleSightCamera(Captain, DeltaTime);
		return;
	}

	FrameRavenSquad(Captain, DeltaTime);
}

void USolidSightManager::FrameRavenSquad(ASolidCharacter* Captain, const float DeltaTime)
{
	if (!Captain || !Captain->CameraBoom || !bFrameCompanions)
	{
		return;
	}

	// Only the locally controlled Captain drives the Squad framing camera.
	if (!Captain->IsLocallyControlled())
	{
		return;
	}

	struct FSquadMember
	{
		FVector Location;
		float CapsuleHalfHeight;
	};

	// Squad ≈ Captain + Companions currently present (not the full Company).
	TArray<FSquadMember, TInlineAllocator<8>> SquadMembers;
	{
		float HalfHeight = 96.f;
		if (const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent())
		{
			HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		}
		SquadMembers.Add({ Captain->GetActorLocation(), HalfHeight });
	}

	if (UWorld* LiveWorld = Captain->GetWorld())
	{
		for (TActorIterator<ASolidCompanionCharacter> It(LiveWorld); It; ++It)
		{
			if (!IsValid(*It) || It->IsStagePreview())
			{
				continue;
			}
			if (FVector::DistSquared2D(Captain->GetActorLocation(), It->GetActorLocation())
				> FramingMaxMemberCm * FramingMaxMemberCm)
			{
				continue;
			}
			float HalfHeight = 96.f;
			if (const UCapsuleComponent* Capsule = It->GetCapsuleComponent())
			{
				HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
			}
			SquadMembers.Add({ It->GetActorLocation(), HalfHeight });
		}
	}

	const bool bSquadHasCompanions = SquadMembers.Num() > 1;
	USpringArmComponent* CameraBoom = Captain->CameraBoom;

	if (bDisableBoomCollisionWhileFraming)
	{
		// SC1-0025 popped narrower when the boom probe hit hills and collapsed arm length.
		CameraBoom->bDoCollisionTest = !bSquadHasCompanions;
	}

	FVector DesiredTargetOffset = FVector::ZeroVector;
	float FramingFitArm = 0.f;

	if (bSquadHasCompanions)
	{
		FVector Center = FVector::ZeroVector;
		for (const FSquadMember& Member : SquadMembers)
		{
			Center += Member.Location;
		}
		Center /= static_cast<float>(SquadMembers.Num());

		FVector ToCenter = Center - Captain->GetActorLocation();
		ToCenter.Z *= 0.45f;
		DesiredTargetOffset = ToCenter;

		FRotator ViewRot = Captain->GetControlRotation();
		if (const APlayerController* PC = Cast<APlayerController>(Captain->GetController()))
		{
			ViewRot = PC->GetControlRotation();
		}
		const FRotationMatrix ViewMatrix(ViewRot);
		const FVector CamRight = ViewMatrix.GetUnitAxis(EAxis::Y);
		const FVector CamUp = ViewMatrix.GetUnitAxis(EAxis::Z);

		float MaxRight = 0.f;
		float MaxUp = 0.f;
		for (const FSquadMember& Member : SquadMembers)
		{
			const FVector Delta = Member.Location - Center;
			MaxRight = FMath::Max(MaxRight, FMath::Abs(FVector::DotProduct(Delta, CamRight)) + 45.f);
			MaxUp = FMath::Max(
				MaxUp,
				FMath::Abs(FVector::DotProduct(Delta, CamUp)) + Member.CapsuleHalfHeight);
		}

		MaxRight += FramingPadding;
		MaxUp += FramingPadding * 0.65f;

		float VerticalFovDeg = Captain->FollowCamera ? Captain->FollowCamera->FieldOfView : 90.f;
		VerticalFovDeg = FMath::Clamp(VerticalFovDeg, 40.f, 120.f);
		const float HalfVFovRad = FMath::DegreesToRadians(VerticalFovDeg * 0.5f);
		const float HalfHFovRad = FMath::Atan(FMath::Tan(HalfVFovRad) * FramingAspectRatio);

		const float DistForWidth = MaxRight / FMath::Max(FMath::Tan(HalfHFovRad), 0.05f);
		const float DistForHeight = MaxUp / FMath::Max(FMath::Tan(HalfVFovRad), 0.05f);
		FramingFitArm = FMath::Clamp(
			FMath::Max(DistForWidth, DistForHeight),
			FramingMinArmLength,
			FramingMaxArmLength);
	}

	// Wheel zoom owns arm length by default. Framing may only pull out if explicitly allowed
	// (otherwise zoom-in hits CameraZoomMin while arm stays long — feels "stuck").
	float DesiredArmLength = UserZoomArmLength;
	if (bSquadHasCompanions && bFramingCanOverrideZoom && FramingFitArm > DesiredArmLength)
	{
		DesiredArmLength = FramingFitArm;
	}
	DesiredArmLength = FMath::Clamp(DesiredArmLength, CameraZoomMin, CameraZoomMax);

	CameraBoom->TargetOffset = FMath::VInterpTo(
		CameraBoom->TargetOffset, DesiredTargetOffset, DeltaTime, FramingOffsetInterpSpeed);

	const float ArmInterpSpeed = (DesiredArmLength > CameraBoom->TargetArmLength)
		? FramingZoomOutSpeed
		: FramingZoomInSpeed;
	CameraBoom->TargetArmLength = FMath::FInterpTo(
		CameraBoom->TargetArmLength, DesiredArmLength, DeltaTime, ArmInterpSpeed);
}

void USolidSightManager::ClampCameraAboveTerrain(ASolidCharacter* Captain, const float DeltaTime)
{
	if (!Captain)
	{
		return;
	}
	UWorld* LiveWorld = Captain->GetWorld();
	if (LiveWorld)
	{
		if (const ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().FreezesCamera())
			{
				return;
			}
		}
	}

	if (IsTrueSight() || IsFalconSight() || IsEagleSight()
		|| !Captain->CameraBoom || !Captain->IsLocallyControlled())
	{
		return;
	}

	if (!LiveWorld)
	{
		return;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(LiveWorld);
	if (!Streamer)
	{
		return;
	}

	USpringArmComponent* CameraBoom = Captain->CameraBoom;
	// Predict camera location the same way USpringArmComponent does (without terrain lift).
	const FRotator ArmRot = CameraBoom->GetTargetRotation();
	const FRotationMatrix ArmMatrix(ArmRot);
	const FVector ArmOrigin = CameraBoom->GetComponentLocation() + CameraBoom->TargetOffset;
	const FVector SocketXY = ArmMatrix.TransformVector(
		FVector(CameraBoom->SocketOffset.X, CameraBoom->SocketOffset.Y, 0.f));
	auto CameraAtScale = [&](float Scale)
	{
		return ArmOrigin
			- ArmRot.Vector() * (CameraBoom->TargetArmLength * Scale)
			+ SocketXY;
	};

	// Keep the camera over clear trail. Do not sample the camera to decide fog amount.
	if (const USolidTerrainMap* Map = Streamer->GetTerrainMap())
	{
		if (Map->IsBuilt())
		{
			const float ClearScale = SolidSight::MaxClearScale([&](float Scale)
			{
				const FVector At = CameraAtScale(Scale);
				return SolidSight::CameraGroundFog(*Map, At.X, At.Y);
			});
			if (ClearScale < 1.f - KINDA_SMALL_NUMBER)
			{
				CameraBoom->TargetArmLength *= ClearScale;
			}
		}
	}

	const FVector DesiredCam = CameraAtScale(1.f);

	const float TerrainZ = Streamer->GetHeightAt(DesiredCam) + Streamer->CollisionHeightBias;
	const float MinCamZ = TerrainZ + CameraTerrainClearance;
	const float NeededLift = FMath::Clamp(
		FMath::Max(0.f, MinCamZ - DesiredCam.Z),
		0.f,
		CameraTerrainLiftMax);

	// Drop lift faster than we add it so the boom does not stay stuck high after cresting a hill.
	const float LiftInterpSpeed = (NeededLift < CameraTerrainLiftCm)
		? CameraTerrainLiftSpeed * 1.8f
		: CameraTerrainLiftSpeed;
	CameraTerrainLiftCm = FMath::FInterpTo(
		CameraTerrainLiftCm, NeededLift, DeltaTime, LiftInterpSpeed);

	// Convert world-up lift into spring-arm local SocketOffset so attachment keeps it.
	const FVector LocalLift = ArmMatrix.InverseTransformVector(FVector(0.f, 0.f, CameraTerrainLiftCm));
	CameraBoom->SocketOffset = FVector(
		CameraBoom->SocketOffset.X,
		CameraBoom->SocketOffset.Y,
		0.f) + LocalLift;
}

void USolidSightManager::SetUserZoomArmLength(const float ArmCm)
{
	UserZoomArmLength = FMath::Clamp(ArmCm, CameraZoomMin, CameraZoomMax);
}

void USolidSightManager::ApplyWheelZoom(const float Axis)
{
	// Clamp axis — some platforms deliver large wheel spikes in one tick.
	const float Clamped = FMath::Clamp(Axis, -3.f, 3.f);
	if (FMath::IsNearlyZero(Clamped))
	{
		return;
	}

	// Scroll up (positive) zooms out → longer arm.
	UserZoomArmLength = FMath::Clamp(
		UserZoomArmLength + Clamped * CameraZoomStep,
		CameraZoomMin,
		CameraZoomMax);
}

void USolidSightManager::Tick(const float DeltaTime)
{
	(void)DeltaTime;
	LookFromPointer();
}

bool USolidSightManager::IsTickable() const
{
	return World.IsValid();
}

bool USolidSightManager::IsTickableWhenPaused() const
{
	return false;
}

bool USolidSightManager::IsTickableInEditor() const
{
	return false;
}

TStatId USolidSightManager::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USolidSightManager, STATGROUP_Tickables);
}

UWorld* USolidSightManager::GetTickableGameObjectWorld() const
{
	return World.Get();
}
