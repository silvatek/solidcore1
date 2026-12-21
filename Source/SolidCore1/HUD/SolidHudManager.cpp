#include "HUD/SolidHudManager.h"

#include "SolidCore1.h"
#include "HUD/SolidHUD.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"

USolidHudManager::~USolidHudManager()
{
	UnbindInput();
}

void USolidHudManager::UnbindInput()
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

void USolidHudManager::BindInput(UWorld* LiveWorld)
{
	if (!LiveWorld || Input.IsValid())
	{
		return;
	}
	World = LiveWorld;
	APlayerController* PC = LiveWorld->GetFirstPlayerController();
	if (!PC)
	{
		TWeakObjectPtr<USolidHudManager> Self(this);
		TWeakObjectPtr<UWorld> WeakWorld = LiveWorld;
		LiveWorld->GetTimerManager().SetTimerForNextTick([Self, WeakWorld]()
		{
			if (USolidHudManager* Manager = Self.Get())
			{
				Manager->BindInput(WeakWorld.Get());
			}
		});
		return;
	}

	UInputComponent* Bound = NewObject<UInputComponent>(this);
	Bound->RegisterComponent();
	Bound->bBlockInput = false;
	Bound->BindKey(EKeys::F12, IE_Pressed, this, &USolidHudManager::ToggleDebugPanelFromInput);
	PC->PushInputComponent(Bound);
	Input = Bound;
	InputOwner = PC;
	UE_LOG(LogSolid, Warning, TEXT("HUD Manager bound F12"));
}

void USolidHudManager::ToggleDebugPanelFromInput()
{
	UE_LOG(LogSolid, Warning, TEXT("HUD Manager F12 pressed"));
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidHUD* HUD = PC ? Cast<ASolidHUD>(PC->GetHUD()) : nullptr;
	if (HUD)
	{
		HUD->ToggleDebugPanel();
	}
}
