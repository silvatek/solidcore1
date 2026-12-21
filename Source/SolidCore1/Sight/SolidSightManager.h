#pragma once

#include "CoreMinimal.h"
#include "SolidSightManager.generated.h"

class UWorld;
class UInputComponent;
class APlayerController;

/**
 * Sight input outside the Captain. F9 and the right stick click cycle sight.
 * The mouse wheel zooms. Outside True Sight the right stick looks.
 * The game mode owns this manager.
 */
UCLASS()
class SOLIDCORE1_API USolidSightManager : public UObject
{
	GENERATED_BODY()

public:
	~USolidSightManager();

	/** Binds F9 and the right stick click on this manager. */
	void BindInput(UWorld* LiveWorld);
	void UnbindInput();
	/** F9. Cycles the sights the game mode allows. */
	void ToggleSightFromInput();
	/** Mouse wheel. Zooms, or scrolls the squad builder, or turns arranged furniture. */
	void Zoom(float Axis);
	/** Right stick. Looks while the sight is not True Sight. */
	void LookFromStick(float Axis);

private:
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UInputComponent> Input;
	TWeakObjectPtr<APlayerController> InputOwner;
	uint64 LastStickLookFrame = 0;
};
