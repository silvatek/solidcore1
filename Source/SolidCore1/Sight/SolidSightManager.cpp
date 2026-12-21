#include "Sight/SolidSightManager.h"

#include "SolidCharacter.h"
#include "SolidCore1.h"
#include "SolidGameInstance.h"
#include "SolidGameMode.h"
#include "SolidPlayerController.h"
#include "SolidSight.h"
#include "Company/SolidSquadBuilder.h"
#include "HUD/SolidPointer.h"
#include "Strongholds/Furnishings/SolidArrange.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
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

	const ESolidSight Sight = Captain->GetSight();
	const ESolidSight Next = SolidSight::Cycle(Sight, Available);
	if (Next == Sight)
	{
		UE_LOG(LogSolid, Warning, TEXT("Sight locked: %s"), SolidSight::Label(Sight));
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
			FSolidSquadBuilder& Page = GameMode->GetUiManager().GetSquadBuilder();
			Page.Scroll(X, Y, Axis);
			Page.Refresh(LiveWorld);
			GameMode->GetUiManager().RefreshShownWidget(LiveWorld);
		}
		return;
	}
	if (GameMode->IsArrangingFurniture())
	{
		if (!GameMode->GetUiManager().IsOverlaid())
		{
			const int32 Steps = FSolidArrange::WheelSteps(Axis);
			if (Steps != 0)
			{
				GameMode->TurnArrangeFurniture(Steps);
			}
		}
		return;
	}
	if (GameMode->GetUiManager().IsOverlaid() || Captain->IsTrueSight())
	{
		return;
	}
	Captain->ApplyWheelZoom(Axis);
}

void USolidSightManager::LookFromStick(const float Axis)
{
	(void)Axis;
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!Captain || Captain->IsTrueSight())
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
	if (!Captain || Captain->IsTrueSight())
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
	if (!Captain || Captain->IsTrueSight() || LookAxis.IsNearlyZero())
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
