#include "SolidUiInput.h"

#include "SolidUiManager.h"
#include "SolidGameMode.h"
#include "Menus/SolidMainMenu.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

void USolidUiInput::Bind(FSolidUiManager* BoundManager, UWorld* LiveWorld)
{
	if (!BoundManager || !LiveWorld || Input.IsValid())
	{
		return;
	}
	Manager = BoundManager;
	World = LiveWorld;
	APlayerController* PC = LiveWorld->GetFirstPlayerController();
	ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>();
	if (!PC || !GameMode)
	{
		TWeakObjectPtr<USolidUiInput> Self(this);
		TWeakObjectPtr<UWorld> WeakWorld = LiveWorld;
		LiveWorld->GetTimerManager().SetTimerForNextTick([Self, WeakWorld, BoundManager]()
		{
			if (USolidUiInput* InputObject = Self.Get())
			{
				InputObject->Bind(BoundManager, WeakWorld.Get());
			}
		});
		return;
	}

	UInputComponent* Bound = NewObject<UInputComponent>(this);
	Bound->RegisterComponent();
	Bound->bBlockInput = false;
	Bound->BindKey(EKeys::F10, IE_Pressed, this, &USolidUiInput::ToggleMainMenuFromInput);
	Bound->BindKey(SolidMainMenu::ControllerKey(), IE_Pressed, this, &USolidUiInput::ToggleMainMenuFromInput);
	PC->PushInputComponent(Bound);
	Input = Bound;
	InputOwner = PC;
}

void USolidUiInput::Unbind()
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
	Manager = nullptr;
}

void USolidUiInput::ToggleMainMenuFromInput()
{
	if (Manager)
	{
		Manager->ToggleMainMenu(World.Get());
	}
}
