#pragma once

#include "CoreMinimal.h"
#include "SolidHudManager.generated.h"

class UWorld;
class UInputComponent;
class APlayerController;

/**
 * HUD toggle input. F12 shows and hides the debug panel.
 * The game mode owns this manager.
 */
UCLASS()
class SOLIDCORE1_API USolidHudManager : public UObject
{
	GENERATED_BODY()

public:
	~USolidHudManager();

	/** Binds HUD toggle keys on this manager. F12 toggles the debug panel. */
	void BindInput(UWorld* LiveWorld);
	void UnbindInput();
	/** F12. Shows or hides the tech readout. */
	void ToggleDebugPanelFromInput();

private:
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UInputComponent> Input;
	TWeakObjectPtr<APlayerController> InputOwner;
};
