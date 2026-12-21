#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SolidUiInput.generated.h"

class FSolidUiManager;
class UInputComponent;
class APlayerController;

/**
 * The UI Manager's Unreal input object.
 * BindKey needs a UObject, so this object binds the UI keys and hands each press
 * to the manager. The game mode owns it.
 */
UCLASS()
class SOLIDCORE1_API USolidUiInput : public UObject
{
	GENERATED_BODY()

public:
	/** Binds F10 and the matching gamepad button, then puts that component on the player input stack. */
	void Bind(FSolidUiManager* Manager, UWorld* LiveWorld);
	void Unbind();

	void ToggleMainMenuFromInput();

private:
	FSolidUiManager* Manager = nullptr;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UInputComponent> Input;
	TWeakObjectPtr<APlayerController> InputOwner;
};
