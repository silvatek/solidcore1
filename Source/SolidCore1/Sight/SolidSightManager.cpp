#include "Sight/SolidSightManager.h"

#include "SolidCharacter.h"
#include "SolidCore1.h"
#include "SolidGameMode.h"
#include "SolidSight.h"
#include "Components/InputComponent.h"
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
